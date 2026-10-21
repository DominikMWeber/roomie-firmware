"""The assistant: page flow, drawing, input."""

import random
import shutil
import sys
import time

from ..content import FLOWS
from ..flow import CHECK, CONVERT, FLASH, MASCOT, build_script, menu_width
from .. import APP_DIR
from ..steps.convert import (DEMO_FILES, MAX_SECONDS, SOUND_NAMES, ConvertError, convert_file,
                             find_raw_files, find_sound_files)
from ..steps.flash import FlashError, find_ports, flash, load_firmware
from .canvas import Canvas, parse_markup, plain, wrap_tokens
from .layout import BOX_H, BOX_TOP, H, STAGE_H, STAGE_TOP, TEXT_W, W
from .sprites import MASCOT_ASCII, SPRITE_W, sprite_pixels, wordmark_pixels
from .theme import RESET

class Assistant:
    def __init__(self, keyboard, theme, char_delay, simulate_failure, locale, simulate=False):
        self.kb = keyboard
        self.locale = locale
        self.t = locale.ui
        self.flow = "full"              # chosen flow (content.FLOWS)
        self.choice = 0                 # highlighted menu entry
        self.total = 0                  # number of steps in the flow
        self.theme = theme
        self.delay = char_delay
        self.simulate_failure = simulate_failure
        self.simulate = simulate or simulate_failure    # only fake the conversion
        self.folder = APP_DIR           # sound files are read from and .raw files written to here
        self.t0 = time.monotonic()
        self.step = 0
        self.finished = False
        self.stage = MASCOT
        self.page = []
        self.reveal = 0
        self.arrow = False
        self.menu = False               # ERLEDIGT box for confirming a task is shown
        self.talk = False
        self.talk_ticks = 0
        self.hint = self.t("hint.nav")
        self.last_size = None
        self.too_small = False          # window smaller than W x H: message instead of the picture
        self.conv = None
        self.result = None              # result of the last ::: run: None, "ok", "partial"
                                        # (conversion: files were missing) or "fail"
        self.answers = {}               # ::: ask: ids of the answers -> chosen id

    # ---- Time-based animations -------------------------------------------

    def blinking(self):
        return (time.monotonic() - self.t0) % 4.0 > 3.82

    def bounce_offset(self):
        if not self.finished:
            return 1
        return int((time.monotonic() - self.t0) * 4) % 2

    # ---- Drawing ------------------------------------------------------------

    def draw(self, compose=None):
        size = shutil.get_terminal_size()
        if size != self.last_size:
            sys.stdout.write(RESET + "\x1b[2J")
            self.last_size = size
        was_too_small = self.too_small
        self.too_small = size.columns < W or size.lines < H + 1
        if was_too_small and not self.too_small and self.kb:
            self.kb.flush()                 # discard keys pressed while the message was shown
        if self.too_small:
            sys.stdout.write(self.compose_too_small(size.columns, size.lines).render(self.theme))
            sys.stdout.flush()
            return
        cv = (compose or self.compose)()
        # centered in a bigger window
        sys.stdout.write(cv.render(self.theme, (size.columns - W) // 2,
                                   (size.lines - H - 1) // 2))
        sys.stdout.flush()

    def compose_too_small(self, width, height):
        """The window is smaller than W x H+1: Pipp squeezed in, plus the message, centered
        in whatever space there is; without Pipp if even he doesn't fit."""
        cv = Canvas(width, height)
        text = self.t("screen.too_small", min_w=W, min_h=H + 1, w=width, h=height)
        lines = wrap_tokens(parse_markup(text), max(1, width - 4))
        art_w = max(len(row) for row in MASCOT_ASCII)
        art = MASCOT_ASCII
        if width < art_w + 2 or height < len(art) + 1 + len(lines):
            art = []
        block = len(art) + (1 if art else 0) + len(lines)
        top = max(0, (height - block) // 2)
        for i, row in enumerate(art):
            cv.put(top + i, (width - art_w) // 2, row)
        top += len(art) + (1 if art else 0)
        for i, line in enumerate(lines):
            cv.put_tokens(top + i, max(0, (width - len(line)) // 2), line)
        return cv

    def new_canvas(self, hint=None):
        cv = Canvas(W, H + 1)
        cv.fill_row(H, "hint")
        cv.put(H, 1, hint or self.hint, "hint")
        quit_hint = self.t("hint.quit")
        cv.put(H, W - 2 - len(quit_hint), quit_hint, "hint")
        return cv

    def compose(self):
        cv = self.new_canvas()
        kind = self.stage[0]
        if kind == "card":                  # step overview: only the card, no dialog box
            self.draw_card(cv, self.stage[1], self.stage[2])
            return cv
        if kind == "wipe":                  # transition across the whole screen
            for r in range(self.stage[1]):
                cv.put(r, 0, "▓" * W, "wipe")
            return cv

        cv.box(BOX_TOP, 0, BOX_H, W, self.t("header.title"))
        if self.finished:
            right = "%s [%s]" % (self.t("header.finished"), "■" * self.total)
        elif self.step:
            right = "%s [%s%s]" % (self.t("header.step", n=self.step, total=self.total),
                                   "■" * self.step, "·" * (self.total - self.step))
        else:
            right = self.t("header.welcome")
        cv.put(BOX_TOP, W - 4 - len(right), " %s " % right, "title")
        remaining = self.reveal
        for i, line in enumerate(self.page):
            cv.put_tokens(BOX_TOP + 1 + i, 2, line[:max(0, remaining)])
            remaining -= len(line)
        if self.arrow:
            cv.put(BOX_TOP + BOX_H - 1, W - 3, "▼", "frame")
        if self.menu:
            self.draw_menu(cv)

        if kind == "mascot":
            self.draw_mascot(cv, STAGE_TOP + self.bounce_offset())
        elif kind == "lists":
            self.draw_lists(cv, self.stage[1])
        elif kind == "choose":
            self.draw_choice(cv, self.t("start_menu.title"),
                             [self.t("start_menu." + flow) for flow in FLOWS])
        elif kind == "ask":
            self.draw_choice(cv, self.stage[1], self.stage[2])
        elif kind in ("convert", "flash", "check"):
            self.draw_progress(cv, self.conv)
        return cv

    def draw_menu(self, cv):
        """ERLEDIGT box at the right of the dialog box (like in Pokemon)."""
        mw = menu_width(self.locale)
        left = W - 2 - mw
        cv.box(BOX_TOP + 1, left, 3, mw)
        cv.put(BOX_TOP + 2, left + 1, "► " + self.t("choice.done"))

    def draw_pixels(self, cv, top, left, pixels):
        color = "p.." in self.theme
        for row in range(len(pixels) // 2):
            upper, lower = pixels[2 * row], pixels[2 * row + 1]
            for x in range(len(upper)):
                if color:
                    cv.put(top + row, left + x, "▀", "p" + upper[x] + lower[x])
                else:
                    # without colors: only dark pixels, as a block silhouette
                    on = (upper[x] in "012345", lower[x] in "012345")
                    ch = {(True, True): "█", (True, False): "▀",
                          (False, True): "▄", (False, False): " "}[on]
                    cv.put(top + row, left + x, ch, "pixel")

    def draw_mascot(self, cv, top):
        pixels = sprite_pixels(self.blinking(), self.talk)
        self.draw_pixels(cv, top, (W - SPRITE_W) // 2, pixels)

    def draw_lists(self, cv, boxes_spec):
        width = W - 4
        boxes = []
        for title, items, numbered, task, notes in boxes_spec:
            body = []
            for n, item in enumerate(items, 1):
                if task:
                    prefix = "[ ] "
                else:
                    prefix = "%d. " % n if numbered else "► "
                wrapped = wrap_tokens(parse_markup(item), width - 4 - len(prefix))
                for j, line in enumerate(wrapped):
                    lead = prefix if j == 0 else " " * len(prefix)
                    body.append(plain(lead, "dim") + line)
            for note in notes:                  # each note is its own paragraph
                if body:
                    body.append([])
                body.extend(wrap_tokens(parse_markup(note), width - 4))
            if task:
                title = self.t("box.task_prefix") + title
            boxes.append((title, body, task))
        total = sum(len(body) + 2 for _, body, _ in boxes)
        row = STAGE_TOP + max(0, (STAGE_H - total) // 2)
        for title, body, task in boxes:
            # task: double frame + checkboxes; info: single frame
            cv.box(row, 2, len(body) + 2, width, title, single=not task)
            for i, line in enumerate(body):
                cv.put_tokens(row + 1 + i, 4, line)
            row += len(body) + 2

    def draw_choice(self, cv, title, labels):
        """Menu on the stage (like the Pokemon start menu): start menu and questions."""
        width = max(len(label) for label in labels) + 8
        height = len(labels) * 2 + 1
        top = STAGE_TOP + (STAGE_H - height) // 2
        left = (W - width) // 2
        cv.box(top, left, height, width, title)
        for i, label in enumerate(labels):
            marker = "► " if i == self.choice else "  "
            cv.put(top + 1 + 2 * i, left + 3, marker + label)

    def draw_card(self, cv, step, title):
        """Step card in the middle of the screen; the ▼ sits on its frame."""
        width = W - 4
        top = (H - 8) // 2
        cv.box(top, 2, 8, width)
        if self.arrow:
            cv.put(top + 7, 2 + width - 3, "▼", "frame")
        label = " %s " % self.t("chapter.card_label", n=step)
        cv.put(top + 2, (W - len(label)) // 2, label, "title")
        cv.put(top + 4, (W - len(title)) // 2, title)
        badges = "  ".join("■" if n <= step else "·" for n in range(1, self.total + 1))
        cv.put(top + 6, (W - len(badges)) // 2, badges, "dim")

    def draw_progress(self, cv, conv):
        """Progress box of the conversion or the flasher: one bar per file."""
        if conv is None:
            return
        width = W - 4
        lines = []
        for i, name in enumerate(conv["names"]):
            marker = "►" if conv["active"] == i else " "
            line = plain("%s%d. %-20.20s %s" % (marker, i + 1, name, conv["label"]))
            if conv["progress"][i] is None:     # length unknown: moving block
                pos = int((time.monotonic() - self.t0) * 12) % 26
                pos = 26 - pos if pos > 13 else pos
                line += plain("[") + plain("░" * pos, "empty") + plain("███", "full")
                line += plain("░" * (13 - pos), "empty") + plain("]     ")
            else:
                filled = conv["progress"][i] * 16 // 100
                line += plain("[") + plain("█" * filled, "full")
                line += plain("░" * (16 - filled), "empty") + plain("] ")
                line += plain("%3d%%" % conv["progress"][i])
            if conv["failed"] == i:
                line = line[:len(line) - 4] + plain(self.t("convert.error"), "hl")
            elif i in conv["skipped"]:
                line = line[:len(line) - 4] + plain(self.t("convert.skipped"), "dim")
            lines.append(line)
        lines.append([])
        lines.append(plain("> " + conv["phase"]))
        lines.append(plain(conv["hexline"], "dim"))

        top = STAGE_TOP + (STAGE_H - len(lines) - 2) // 2
        cv.box(top, 2, len(lines) + 2, width, conv["title"])
        for i, line in enumerate(lines):
            cv.put_tokens(top + 1 + i, 4, line)

    def compose_title(self):
        cv = self.new_canvas(self.t("hint.start"))
        logo = wordmark_pixels()
        self.draw_pixels(cv, 0, (W - len(logo[0])) // 2, logo)
        self.draw_mascot(cv, 8)
        if int((time.monotonic() - self.t0) * 2) % 2 == 0:
            press = self.t("title_screen.press_enter")
            cv.put(H - 1, (W - len(press)) // 2, press, "bg")
        return cv

    # ---- Input --------------------------------------------------------------

    def sleep_poll(self, duration):
        """Waits `duration` seconds; returns 'back', 'enter' or None."""
        end = time.monotonic() + duration
        pressed = None
        while True:
            key = self.kb.poll()
            if key == "back" or (key == "enter" and pressed is None):
                pressed = key
            remaining = end - time.monotonic()
            if remaining <= 0:
                return pressed
            time.sleep(min(0.01, remaining))

    def wait_key(self, compose=None, arrow=True, allow_back=True):
        """Animates until ENTER (or BACKSPACE) is pressed."""
        last = None
        while True:
            t = time.monotonic() - self.t0
            state = (arrow and int(t * 2.5) % 2 == 0, self.blinking(),
                     self.bounce_offset(), int(t * 2) % 2)
            if state != last:
                self.arrow = state[0]
                self.draw(compose)
                last = state
            key = self.kb.poll()
            if self.too_small:              # don't turn pages blindly
                key = None
            if key == "enter" or (key == "back" and allow_back):
                self.arrow = False
                return key
            time.sleep(0.02)

    def wait_menu(self):
        """Start menu: choose a flow (sets self.flow); returns 'enter' or 'back'."""
        flows = list(FLOWS)
        key = self.wait_choice(flows, self.flow)
        if key == "enter":
            self.flow = flows[self.choice]
        return key

    def wait_ask(self, options):
        """Answers a question (::: ask); the answer applies to when= of the following blocks.
        A (new) conversion result has to be produced again afterwards."""
        key = self.wait_choice(options, self.answers.get(options))
        if key == "enter":
            self.answers[options] = options[self.choice]
            self.result = None
        return key

    def wait_choice(self, options, current):
        """Choose an entry with the arrow keys (preselected: current, else the first), ENTER
        confirms (self.choice); returns 'enter' or 'back'."""
        self.choice = options.index(current) if current in options else 0
        self.hint = self.t("hint.choose")
        self.kb.flush()                     # don't count earlier keys as a choice
        last = None
        try:
            while True:
                state = (self.choice, int((time.monotonic() - self.t0) * 2))
                if state != last:
                    self.draw()
                    last = state
                key = self.kb.poll()
                if self.too_small:          # don't choose blindly
                    key = None
                if key in ("up", "down"):
                    self.choice = (self.choice + (1 if key == "down" else -1)) % len(options)
                elif key == "enter":
                    return "enter"
                elif key == "back":
                    return "back"
                time.sleep(0.02)
        finally:
            self.hint = self.t("hint.nav")

    def wait_confirm(self):
        """Confirm a task with ERLEDIGT (ENTER); returns 'enter' or 'back' (BACKSPACE)."""
        self.menu = True
        self.hint = self.t("hint.confirm")
        self.kb.flush()                     # don't count earlier keys as an answer
        try:
            return self.wait_key(arrow=False)
        finally:
            self.menu = False
            self.hint = self.t("hint.nav")

    # ---- Pages ----------------------------------------------------------------

    def type_page(self, lines):
        """Types the page character by character; ENTER shows all of it at once."""
        self.page = lines
        self.reveal = 0
        self.arrow = False
        flat = [ch for line in lines for ch, _ in line]
        key = None
        while self.reveal < len(flat):
            ch = flat[self.reveal]
            self.reveal += 1
            if ch != " ":
                self.talk_ticks += 1
            self.talk = (self.talk_ticks // 3) % 2 == 1
            self.draw()
            key = self.sleep_poll(self.delay * (8 if ch in ".!?:" else 1))
            if key:
                self.reveal = len(flat)
                break
        self.talk = False
        self.draw()
        return key

    def show(self, entry, forward):
        """Shows a page; returns 'enter' or 'back'."""
        self.step = entry["step"]
        self.total = entry["total"]
        self.finished = entry["finished"]
        self.hint = self.t("hint.nav")
        if forward and entry["wipe"]:
            self.page = []
            for k in range(H + 1):
                self.stage = ("wipe", k)
                self.draw()
                time.sleep(0.02)
            self.kb.flush()
        self.stage = entry["stage"]
        if forward:
            if self.type_page(entry["lines"]) == "back":
                return "back"
        else:
            # paged back: show the whole page at once
            self.page = entry["lines"]
            self.reveal = sum(len(line) for line in self.page)
        if entry["confirm"]:
            return self.wait_confirm()
        if entry["choose"]:
            return self.wait_menu()
        if entry["ask"]:
            return self.wait_ask(entry["ask"])
        return self.wait_key()

    def applies(self, entry):
        """when= is met: by the result of the last ::: run or by an answer to a question."""
        return entry["when"] in (None, self.result, *self.answers.values())

    def visible(self, entry):
        return entry["kind"] == "page" and self.applies(entry)

    def run(self, start_step):
        """Title, welcome with start menu, then the chosen flow. BACKSPACE on its first page
        leads back to the start menu. --chapter N starts directly in the full flow."""
        self.wait_key(self.compose_title, arrow=False, allow_back=False)
        welcome = build_script(self.locale, None)
        start, forward = 0, True
        while True:
            if not start_step:
                self.play(welcome, start, forward, leave_back=False)
            script = build_script(self.locale, self.flow)
            first = next(k for k, e in enumerate(script) if e["step"] >= start_step)
            if self.play(script, first) == "done":
                return
            start_step = 0
            start, forward = len(welcome) - 1, False    # back: show the start menu at once

    def play(self, script, i, forward=True, leave_back=True):
        """Plays pages from index i; returns 'done', or 'back' if leave_back is set and
        BACKSPACE was pressed on the first page."""
        while i < len(script):
            entry = script[i]
            if entry["kind"] == "run":
                if self.applies(entry):
                    action = {"convert": self.convert_sounds, "flash": self.flash_firmware,
                              "check": self.check_sounds}
                    self.result = action[entry["action"]]()
                i += 1
                continue
            if not self.visible(entry):
                i += 1
                continue
            if self.show(entry, forward) == "back":
                prev = i - 1
                while prev >= 0 and not self.visible(script[prev]):
                    prev -= 1
                if prev >= 0:
                    i = prev
                elif leave_back:
                    return "back"
                forward = False
                continue
            if entry["end"]:
                break
            forward = True
            i += 1
        return "done"

    # ---- Conversion --------------------------------------------------------

    def start_job(self, names, stage, prefix, title):
        """Shows the progress box (stage CONVERT/FLASH) and types the intro "<prefix>.intro"."""
        conv = {"names": names, "progress": [0] * len(names), "active": None,
                "failed": None, "skipped": set(), "phase": "", "hexline": "",
                "title": title, "label": self.t(prefix + ".bar_label")}
        self.conv = conv
        self.stage = stage
        self.hint = self.t("hint.wait")
        self.type_page(wrap_tokens(parse_markup(self.t(prefix + ".intro")), TEXT_W))
        return conv

    def start_conversion(self, names):
        title = self.t("convert.box_title_sim" if self.simulate else "convert.box_title")
        return self.start_job(names, CONVERT, "convert", title)

    def finish_conversion(self, conv, ok):
        """Returns "ok", "partial" (missing files were skipped) or "fail"."""
        conv["active"] = None
        if ok:
            total = len(conv["names"])
            conv["phase"] = self.t("convert.done", n=total - len(conv["skipped"]), total=total)
        self.hint = self.t("hint.nav")
        self.draw()
        self.kb.flush()                     # discard keys pressed during the conversion
        if not ok:
            return "fail"
        return "partial" if conv["skipped"] else "ok"

    def convert_sounds(self):
        """Converts those of the 5 sound files that are present (steps/convert.py) and skips
        missing ones; returns "ok", "partial" (at least one was missing) or "fail" (none
        found, or one unreadable). Each file is converted first (usually takes a fraction
        of a second), then its real progress events are replayed over REPLAY_SECONDS so the
        bar is visible."""
        if self.simulate:
            return self.simulate_conversion()
        found = find_sound_files(self.folder)
        names = [found[n].name if n in found else n + ".*" for n in SOUND_NAMES]
        conv = self.start_conversion(names)
        if not found:
            conv["skipped"] = set(range(len(names)))
            conv["phase"] = self.t("convert.none")
            return self.finish_conversion(conv, False)
        for i, name in enumerate(SOUND_NAMES):
            conv["active"] = i
            if name not in found:
                conv["skipped"].add(i)
                conv["phase"] = self.t("convert.missing", name=names[i])
                self.draw()
                self.sleep_poll(self.SKIP_SECONDS)  # leave it up long enough to read
                continue
            events, error = [], False
            try:
                for event in convert_file(found[name], self.folder / (name + ".raw"),
                                          MAX_SECONDS[name]):
                    events.append(event)
            except ConvertError:
                error = True
            self.replay(conv, i, events, names[i], name)
            if error:
                conv["failed"] = i
                conv["phase"] = self.t("convert.aborted", name=names[i])
                return self.finish_conversion(conv, False)
            conv["progress"][i] = 100
        return self.finish_conversion(conv, True)

    REPLAY_SECONDS = 0.8
    SKIP_SECONDS = 0.4                      # minimum time "ueberspringe ..." stays visible
    # share of REPLAY_SECONDS per phase; even a phase with a single event (trim,
    # normalize) stays up long enough to read
    PHASE_WEIGHT = {"decode": 6, "trim": 1, "normalize": 1, "write": 2}

    def replay(self, conv, i, events, src, name):
        """Replays one file's events stretched in time (phase, percent, hex dump).
        Progress: decode 0..80 %, trim/normalize 85 %, write 85..100 %."""
        runs = []                           # consecutive events of the same phase
        for event in events:
            if runs and runs[-1][0] == event[0]:
                runs[-1][1].append(event)
            else:
                runs.append((event[0], [event]))
        weight = sum(self.PHASE_WEIGHT[phase] for phase, _ in runs)
        offset = {"decode": 0, "write": 0}
        for phase, run in runs:
            duration = self.REPLAY_SECONDS * self.PHASE_WEIGHT[phase] / weight
            start = time.monotonic()
            shown = -1
            while True:
                elapsed = time.monotonic() - start
                k = min(len(run) - 1, int(elapsed / duration * len(run)))
                for _, frac, data in run[shown + 1:k + 1]:
                    self.apply_event(conv, i, phase, frac, src, name)
                    if data:
                        conv["hexline"] = "%06x: " % offset[phase] + " ".join(
                            "%02x" % b for b in data[:16])
                        offset[phase] += len(data)
                shown = k
                self.draw()
                if k == len(run) - 1 and elapsed >= duration:
                    break
                self.sleep_poll(0.03)           # ignore keys meanwhile

    def apply_event(self, conv, i, phase, frac, src, name):
        if phase == "decode":
            conv["phase"] = self.t("convert.decode", name=src)
            conv["progress"][i] = None if frac is None else int(frac * 80)
        elif phase == "trim":
            conv["phase"] = self.t("convert.trim", seconds=MAX_SECONDS[name])
            conv["progress"][i] = 85
        elif phase == "normalize":
            conv["phase"] = self.t("convert.normalize")
            conv["progress"][i] = 85
        else:
            conv["phase"] = self.t("convert.write", out=name + ".raw")
            conv["progress"][i] = 85 + int(frac * 15)

    def simulate_conversion(self):
        """--simulate: only the nerdy progress bar, no real conversion."""
        names = DEMO_FILES
        conv = self.start_conversion(names)
        ok = True
        offset = 0
        for i, name in enumerate(names):
            conv["active"] = i
            while conv["progress"][i] < 100:
                p = min(100, conv["progress"][i] + random.randint(2, 7))
                conv["progress"][i] = p
                if p < 20:
                    conv["phase"] = self.t("convert.decode", name=name)
                elif p < 45:
                    conv["phase"] = self.t("convert.resample")
                elif p < 65:
                    conv["phase"] = self.t("convert.downmix")
                elif p < 85:
                    conv["phase"] = self.t("convert.normalize")
                else:
                    conv["phase"] = self.t("convert.write", out=name.rsplit(".", 1)[0] + ".raw")
                offset += 16
                conv["hexline"] = "%06x: " % offset + " ".join(
                    "%02x" % random.randrange(256) for _ in range(16))
                if self.simulate_failure and i == 2 and p >= 60:
                    conv["failed"] = i
                    conv["phase"] = self.t("convert.aborted", name=name)
                    ok = False
                    break
                self.draw()
                self.sleep_poll(0.04)           # ignore keys meanwhile
            if not ok:
                break
        return self.finish_conversion(conv, ok)

    # ---- Flasher ------------------------------------------------------------

    PORT_WAIT_SECONDS = 30                  # how long to look for a roomie on USB
    FIRMWARE_DIR = "firmware"               # in self.folder: images + flash.json

    def flash_firmware(self):
        """Waits for a roomie on USB and flashes the bundled firmware (steps/flash.py);
        returns "ok" or "fail". The reason for a failure is on the phase line."""
        if self.simulate:
            return self.simulate_flash()
        try:
            firmware = load_firmware(self.folder / self.FIRMWARE_DIR)
        except FlashError:
            conv = self.start_job([], FLASH, "flash", self.t("flash.box_title"))
            conv["phase"] = self.t("flash.no_firmware")
            return self.finish_flash(conv, False)
        names = [image.path.name for image in firmware.images]
        conv = self.start_job(names, FLASH, "flash", self.t("flash.box_title"))
        port = self.wait_for_port(conv)
        if port is None:
            conv["phase"] = self.t("flash.no_device")
            return self.finish_flash(conv, False)
        conv["hexline"] = self.t("flash.port", port=port, version=firmware.version)
        last_draw = [0.0]

        def on_event(phase, index, frac):
            if phase == "write":
                conv["active"] = index
                conv["progress"][index] = int(frac * 100)
                image = firmware.images[index]
                conv["phase"] = self.t("flash.write", name=image.path.name,
                                       address="0x%05x" % image.address)
            else:
                conv["active"] = None
                conv["phase"] = self.t("flash." + phase, port=port)
            now = time.monotonic()
            if phase != "write" or frac in (0.0, 1.0) or now - last_draw[0] >= 0.03:
                last_draw[0] = now
                self.draw()

        try:
            flash(port, firmware, on_event)
        except FlashError as e:
            conv["failed"] = conv["active"]
            conv["phase"] = self.t("flash." + e.kind, port=port)
            detail = e.detail.strip().splitlines()
            conv["hexline"] = detail[0][:W - 8] if detail else ""   # esptool's own message
            return self.finish_flash(conv, False)
        conv["phase"] = self.t("flash.done", version=firmware.version)
        return self.finish_flash(conv, True)

    def wait_for_port(self, conv):
        """Looks for a roomie on USB for PORT_WAIT_SECONDS; returns its port or None."""
        end = time.monotonic() + self.PORT_WAIT_SECONDS
        while True:
            ports = find_ports()
            if ports:
                return ports[0]
            remaining = end - time.monotonic()
            if remaining <= 0:
                return None
            conv["phase"] = self.t("flash.waiting", seconds=int(remaining + 0.99))
            self.draw()
            self.sleep_poll(0.25)               # ignore keys meanwhile

    def finish_flash(self, conv, ok):
        conv["active"] = None
        self.hint = self.t("hint.nav")
        self.draw()
        self.kb.flush()                     # discard keys pressed while flashing
        return "ok" if ok else "fail"

    def simulate_flash(self):
        """--simulate: the flasher's progress box without a roomie; --simulate-failure fails
        while writing the app."""
        names = ["bootloader.bin", "partitions.bin", "ota_data_initial.bin", "firmware.bin"]
        conv = self.start_job(names, FLASH, "flash", self.t("flash.box_title_sim"))
        conv["hexline"] = self.t("flash.port", port="SIMULATION", version="v0.0.0")
        for phase in ("connect", "stub"):
            conv["phase"] = self.t("flash." + phase, port="SIMULATION")
            self.draw()
            self.sleep_poll(0.5)
        for i, name in enumerate(names):
            conv["active"] = i
            conv["phase"] = self.t("flash.write", name=name, address="0x%05x" % 0)
            while conv["progress"][i] < 100:
                conv["progress"][i] = min(100, conv["progress"][i] + random.randint(2, 9))
                if self.simulate_failure and i == 3 and conv["progress"][i] >= 50:
                    conv["failed"] = i
                    conv["phase"] = self.t("flash.failed", port="SIMULATION")
                    return self.finish_flash(conv, False)
                self.draw()
                self.sleep_poll(0.04)           # ignore keys meanwhile
        conv["phase"] = self.t("flash.done", version="v0.0.0")
        return self.finish_flash(conv, True)

    # ---- Check for the converted files (another roomie) -------------------

    CHECK_SECONDS = 0.25                    # per file, so the check can be followed

    def check_sounds(self):
        """Are all 5 .raw files from an earlier run in the folder? Shows them in the progress
        box (missing ones as FEHLT); returns "ok" or "fail"."""
        names = [name + ".raw" for name in SOUND_NAMES]
        conv = self.start_job(names, CHECK, "check", self.t("check.box_title"))
        found = find_raw_files(self.folder)
        for i, name in enumerate(SOUND_NAMES):
            conv["active"] = i
            conv["phase"] = self.t("check.looking", name=names[i])
            if name in found:
                conv["progress"][i] = 100
            else:
                conv["skipped"].add(i)
            self.draw()
            self.sleep_poll(self.CHECK_SECONDS)     # ignore keys meanwhile
        conv["active"] = None
        missing = len(conv["skipped"])
        conv["phase"] = (self.t("check.missing", n=missing, total=len(names)) if missing
                         else self.t("check.done", n=len(names)))
        self.hint = self.t("hint.nav")
        self.draw()
        self.kb.flush()                     # discard keys pressed during the check
        return "fail" if missing else "ok"

