"""Der Assistent: Seitenablauf, Zeichnen, Eingabe."""

import random
import shutil
import sys
import time

from ..flow import CONVERT, MASCOT, build_script
from ..steps.convert import find_sound_files
from .canvas import Canvas, parse_markup, plain, wrap_tokens
from .sprites import SPRITES, sprite_pixels, wordmark_pixels
from .theme import RESET

class Assistant:
    def __init__(self, keyboard, theme, char_delay, simulate_failure, locale, layout):
        self.kb = keyboard
        self.L = layout
        self.sprite = SPRITES[layout.sprite]
        self.locale = locale
        self.t = locale.ui
        self.total = len(locale.step_titles)
        self.theme = theme
        self.delay = char_delay
        self.simulate_failure = simulate_failure
        self.t0 = time.monotonic()
        self.step = 0
        self.finished = False
        self.stage = MASCOT
        self.page = []
        self.reveal = 0
        self.arrow = False
        self.talk = False
        self.talk_ticks = 0
        self.hint = self.nav_hint()
        self.last_size = None
        self.too_small = False          # Fenster kleiner als das Layout: Hinweis statt Bild
        self.conv = None
        self.conv_result = None         # None, "ok" oder "fail"

    # ---- Zeit-basierte Animationen ---------------------------------------

    def blinking(self):
        return (time.monotonic() - self.t0) % 4.0 > 3.82

    def bounce_offset(self):
        if not self.finished:
            return 1
        return int((time.monotonic() - self.t0) * 4) % 2

    # ---- Zeichnen ----------------------------------------------------------

    def draw(self, compose=None):
        size = shutil.get_terminal_size()
        if size != self.last_size:
            sys.stdout.write(RESET + "\x1b[2J")
            self.last_size = size
        was_too_small = self.too_small
        self.too_small = size.columns < self.L.w or size.lines < self.L.h + 1
        if was_too_small and not self.too_small and self.kb:
            self.kb.flush()                 # waehrend des Hinweises gedrueckte Tasten verwerfen
        if self.too_small:
            sys.stdout.write("\x1b[H" + RESET + self.t(
                "screen.too_small", min_w=self.L.w, min_h=self.L.h + 1,
                w=size.columns, h=size.lines))
            sys.stdout.flush()
            return
        cv = (compose or self.compose)()
        # im groesseren Fenster mittig
        sys.stdout.write(cv.render(self.theme, (size.columns - self.L.w) // 2,
                                   (size.lines - self.L.h - 1) // 2))
        sys.stdout.flush()

    def nav_hint(self):
        """Bedienhinweis (ENTER/RUECKTASTE) nur in der Begruessung, danach nicht mehr."""
        return self.t("hint.nav") if self.step == 0 else ""

    def new_canvas(self, hint=None):
        cv = Canvas(self.L.w, self.L.h + 1)
        cv.fill_row(self.L.h, "hint")
        cv.put(self.L.h, 1, hint or self.hint, "hint")
        quit_hint = self.t("hint.quit")
        cv.put(self.L.h, self.L.w - 2 - len(quit_hint), quit_hint, "hint")
        return cv

    def compose(self):
        cv = self.new_canvas()

        cv.box(self.L.box_top, 0, self.L.box_h, self.L.w, self.t("header.title"))
        if self.finished:
            right = "%s [%s]" % (self.t("header.finished"), "■" * self.total)
        elif self.step:
            right = "%s [%s%s]" % (self.t("header.step", n=self.step, total=self.total),
                                   "■" * self.step, "·" * (self.total - self.step))
        else:
            right = self.t("header.welcome")
        cv.put(self.L.box_top, self.L.w - 4 - len(right), " %s " % right, "title")
        remaining = self.reveal
        for i, line in enumerate(self.page):
            cv.put_tokens(self.L.box_top + 1 + i, 2, line[:max(0, remaining)])
            remaining -= len(line)
        if self.arrow:
            cv.put(self.L.box_top + self.L.box_h - 1, self.L.w - 3, "▼", "frame")

        kind = self.stage[0]
        if kind == "mascot":
            self.draw_mascot(cv, self.L.stage_top + self.bounce_offset())
        elif kind == "lists":
            self.draw_lists(cv, self.stage[1])
        elif kind == "card":
            self.draw_card(cv, self.stage[1])
        elif kind == "convert":
            self.draw_convert(cv, self.conv)
        elif kind == "wipe":
            for r in range(self.stage[1]):
                cv.put(self.L.stage_top + r, 0, "▓" * self.L.w, "wipe")
        return cv

    def draw_pixels(self, cv, top, left, pixels):
        color = "p.." in self.theme
        for row in range(len(pixels) // 2):
            upper, lower = pixels[2 * row], pixels[2 * row + 1]
            for x in range(len(upper)):
                if color:
                    cv.put(top + row, left + x, "▀", "p" + upper[x] + lower[x])
                else:
                    # ohne Farben: nur dunkle Pixel als Block-Silhouette
                    on = (upper[x] in "Xd", lower[x] in "Xd")
                    ch = {(True, True): "█", (True, False): "▀",
                          (False, True): "▄", (False, False): " "}[on]
                    cv.put(top + row, left + x, ch, "pixel")

    def draw_mascot(self, cv, top):
        pixels = sprite_pixels(self.sprite, self.blinking(), self.talk)
        self.draw_pixels(cv, top, (self.L.w - self.sprite.width) // 2, pixels)

    def draw_lists(self, cv, boxes_spec):
        width = self.L.w - 4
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
            for note in notes:
                body.extend(wrap_tokens(parse_markup(note), width - 4))
            if task:
                title = self.t("box.task_prefix") + title
            boxes.append((title, body, task))
        total = sum(len(body) + 2 for _, body, _ in boxes)
        row = self.L.stage_top + max(0, (self.L.stage_h - total) // 2)
        for title, body, task in boxes:
            # Aufgabe: Doppelrahmen + Checkboxen; Info: einfacher Rahmen
            cv.box(row, 2, len(body) + 2, width, title, single=not task)
            for i, line in enumerate(body):
                cv.put_tokens(row + 1 + i, 4, line)
            row += len(body) + 2

    def draw_card(self, cv, step):
        width = self.L.w - 4
        top = self.L.stage_top + (self.L.stage_h - 8) // 2
        cv.box(top, 2, 8, width)
        label = " %s " % self.t("chapter.card_label", n=step)
        cv.put(top + 2, (self.L.w - len(label)) // 2, label, "title")
        title = self.locale.step_titles[step - 1]
        cv.put(top + 4, (self.L.w - len(title)) // 2, title)
        badges = "  ".join("■" if n <= step else "·" for n in range(1, self.total + 1))
        cv.put(top + 6, (self.L.w - len(badges)) // 2, badges, "dim")

    def draw_convert(self, cv, conv):
        if conv is None:
            return
        width = self.L.w - 4
        lines = []
        for i, name in enumerate(conv["names"]):
            marker = "►" if conv["active"] == i else " "
            filled = conv["progress"][i] * 16 // 100
            line = plain("%s%d. %-16.16s %s" % (marker, i + 1, name, self.t("convert.bar_label")))
            line += plain("[") + plain("█" * filled, "full") + plain("░" * (16 - filled), "empty")
            line += plain("] ")
            if conv["failed"] == i:
                line += plain(self.t("convert.error"), "hl")
            else:
                line += plain("%3d%%" % conv["progress"][i])
            lines.append(line)
        lines.append([])
        lines.append(plain("> " + conv["phase"]))
        lines.append(plain(conv["hexline"], "dim"))

        top = self.L.stage_top + (self.L.stage_h - len(lines) - 2) // 2
        cv.box(top, 2, len(lines) + 2, width, self.t("convert.box_title"))
        for i, line in enumerate(lines):
            cv.put_tokens(top + 1 + i, 4, line)

    def compose_title(self):
        cv = self.new_canvas(self.t("hint.start"))
        logo = wordmark_pixels()
        self.draw_pixels(cv, 1, (self.L.w - len(logo[0])) // 2, logo)
        subtitle = self.t("title_screen.subtitle")
        cv.put(7, (self.L.w - len(subtitle)) // 2, subtitle, "dim")
        self.draw_mascot(cv, 8)
        if int((time.monotonic() - self.t0) * 2) % 2 == 0:
            press = self.t("title_screen.press_enter")
            cv.put(self.L.h - 1, (self.L.w - len(press)) // 2, press, "bg")
        return cv

    # ---- Eingabe ------------------------------------------------------------

    def sleep_poll(self, duration):
        """Wartet `duration` Sekunden; liefert 'back', 'enter' oder None."""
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
        """Animiert, bis ENTER (oder RUECKTASTE) gedrueckt wird."""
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
            if self.too_small:              # nicht blind weiterblaettern
                key = None
            if key == "enter" or (key == "back" and allow_back):
                self.arrow = False
                return key
            time.sleep(0.02)

    # ---- Seiten ---------------------------------------------------------------

    def type_page(self, lines):
        """Schreibt die Seite Zeichen fuer Zeichen; ENTER zeigt sie sofort ganz."""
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
        """Zeigt eine Seite; liefert 'enter' oder 'back'."""
        self.step = entry["step"]
        self.finished = entry["finished"]
        self.hint = self.nav_hint()
        if forward and entry["wipe"]:
            self.page = []
            for k in range(self.L.stage_h + 1):
                self.stage = ("wipe", k)
                self.draw()
                time.sleep(0.02)
            self.kb.flush()
        self.stage = entry["stage"]
        if forward:
            if self.type_page(entry["lines"]) == "back":
                return "back"
        else:
            # zurueckgeblaettert: Seite sofort komplett zeigen
            self.page = entry["lines"]
            self.reveal = sum(len(line) for line in self.page)
        return self.wait_key()

    def visible(self, entry):
        return entry["kind"] == "page" and entry["when"] in (None, self.conv_result)

    def run(self, start_step):
        self.wait_key(self.compose_title, arrow=False, allow_back=False)
        script = build_script(self.locale, self.L)
        i = next(k for k, e in enumerate(script) if e["step"] >= start_step)
        forward = True
        while i < len(script):
            entry = script[i]
            if entry["kind"] == "convert":
                self.conv_result = "ok" if self.simulate_conversion() else "fail"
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
                forward = False
                continue
            if entry["end"]:
                return
            forward = True
            i += 1

    def simulate_conversion(self):
        """Prototyp: nur der nerdige Ladebalken, keine echte Umwandlung."""
        names, _ = find_sound_files()
        conv = {"names": names, "progress": [0] * len(names), "active": 0,
                "failed": None, "phase": "", "hexline": ""}
        self.conv = conv
        self.stage = CONVERT
        self.hint = self.t("hint.wait")
        self.type_page(wrap_tokens(parse_markup(self.t("convert.intro")), self.L.text_w))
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
                    conv["phase"] = self.t("convert.write")
                offset += 16
                conv["hexline"] = "%06x: " % offset + " ".join(
                    "%02x" % random.randrange(256) for _ in range(16))
                if self.simulate_failure and i == 2 and p >= 60:
                    conv["failed"] = i
                    conv["phase"] = self.t("convert.aborted", name=name)
                    ok = False
                    break
                self.draw()
                self.sleep_poll(0.04)           # Tasten waehrenddessen ignorieren
            if not ok:
                break
        conv["active"] = None
        if ok:
            conv["phase"] = self.t("convert.done", n=len(names), total=len(names))
        self.hint = self.nav_hint()
        self.draw()
        self.kb.flush()
        return ok
