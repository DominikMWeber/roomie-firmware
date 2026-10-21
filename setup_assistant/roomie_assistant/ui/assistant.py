"""Der Assistent: Seitenablauf, Zeichnen, Eingabe."""

import random
import shutil
import sys
import time

from ..content import FLOWS
from ..flow import CONVERT, MASCOT, build_script, menu_width
from .. import APP_DIR
from ..steps.convert import (DEMO_FILES, MAX_SECONDS, SOUND_NAMES, ConvertError, convert_file,
                             find_sound_files)
from .canvas import Canvas, parse_markup, plain, wrap_tokens
from .layout import BOX_H, BOX_TOP, H, STAGE_H, STAGE_TOP, TEXT_W, W
from .sprites import SPRITE_W, sprite_pixels, wordmark_pixels
from .theme import RESET

class Assistant:
    def __init__(self, keyboard, theme, char_delay, simulate_failure, locale, simulate=False):
        self.kb = keyboard
        self.locale = locale
        self.t = locale.ui
        self.flow = "full"              # gewaehlter Ablauf (content.FLOWS)
        self.choice = 0                 # markierter Eintrag im Startmenue
        self.total = 0                  # Anzahl Schritte des Ablaufs
        self.theme = theme
        self.delay = char_delay
        self.simulate_failure = simulate_failure
        self.simulate = simulate or simulate_failure    # Konvertierung nur vorspielen
        self.folder = APP_DIR           # hier liegen die Klangdateien, hierhin die .raw-Dateien
        self.t0 = time.monotonic()
        self.step = 0
        self.finished = False
        self.stage = MASCOT
        self.page = []
        self.reveal = 0
        self.arrow = False
        self.menu = False               # ERLEDIGT-Kasten zur Bestaetigung einer Aufgabe sichtbar
        self.talk = False
        self.talk_ticks = 0
        self.hint = self.t("hint.nav")
        self.last_size = None
        self.too_small = False          # Fenster kleiner als W x H: Hinweis statt Bild
        self.conv = None
        self.conv_result = None         # None, "ok", "partial" (Dateien fehlten) oder "fail"
        self.answers = {}               # ::: ask: ids der Antworten -> gewaehlte id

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
        self.too_small = size.columns < W or size.lines < H + 1
        if was_too_small and not self.too_small and self.kb:
            self.kb.flush()                 # waehrend des Hinweises gedrueckte Tasten verwerfen
        if self.too_small:
            sys.stdout.write("\x1b[H" + RESET + self.t("screen.too_small", min_w=W, min_h=H + 1,
                                                         w=size.columns, h=size.lines))
            sys.stdout.flush()
            return
        cv = (compose or self.compose)()
        # im groesseren Fenster mittig
        sys.stdout.write(cv.render(self.theme, (size.columns - W) // 2,
                                   (size.lines - H - 1) // 2))
        sys.stdout.flush()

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
        if kind == "card":                  # Schrittuebersicht: nur die Karte, kein Balken
            self.draw_card(cv, self.stage[1], self.stage[2])
            return cv
        if kind == "wipe":                  # Uebergang ueber den ganzen Bildschirm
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
        elif kind == "convert":
            self.draw_convert(cv, self.conv)
        return cv

    def draw_menu(self, cv):
        """ERLEDIGT-Kasten rechts im Gespraechsbalken (wie bei Pokemon)."""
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
                    # ohne Farben: nur dunkle Pixel als Block-Silhouette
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
            for note in notes:                  # jeder Hinweis ein eigener Absatz
                if body:
                    body.append([])
                body.extend(wrap_tokens(parse_markup(note), width - 4))
            if task:
                title = self.t("box.task_prefix") + title
            boxes.append((title, body, task))
        total = sum(len(body) + 2 for _, body, _ in boxes)
        row = STAGE_TOP + max(0, (STAGE_H - total) // 2)
        for title, body, task in boxes:
            # Aufgabe: Doppelrahmen + Checkboxen; Info: einfacher Rahmen
            cv.box(row, 2, len(body) + 2, width, title, single=not task)
            for i, line in enumerate(body):
                cv.put_tokens(row + 1 + i, 4, line)
            row += len(body) + 2

    def draw_choice(self, cv, title, labels):
        """Auswahlmenue auf der Buehne (wie das Pokemon-Startmenue): Startmenue und Fragen."""
        width = max(len(label) for label in labels) + 8
        height = len(labels) * 2 + 1
        top = STAGE_TOP + (STAGE_H - height) // 2
        left = (W - width) // 2
        cv.box(top, left, height, width, title)
        for i, label in enumerate(labels):
            marker = "► " if i == self.choice else "  "
            cv.put(top + 1 + 2 * i, left + 3, marker + label)

    def draw_card(self, cv, step, title):
        """Schrittkarte mitten auf dem Bildschirm; das ▼ sitzt auf ihrem Rahmen."""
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

    def draw_convert(self, cv, conv):
        if conv is None:
            return
        width = W - 4
        lines = []
        for i, name in enumerate(conv["names"]):
            marker = "►" if conv["active"] == i else " "
            line = plain("%s%d. %-16.16s %s" % (marker, i + 1, name, self.t("convert.bar_label")))
            if conv["progress"][i] is None:     # Laenge unbekannt: wandernder Block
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
        title = self.t("convert.box_title_sim" if self.simulate else "convert.box_title")
        cv.box(top, 2, len(lines) + 2, width, title)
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

    def wait_menu(self):
        """Startmenue: Ablauf waehlen (setzt self.flow); liefert 'enter' oder 'back'."""
        flows = list(FLOWS)
        key = self.wait_choice(flows, self.flow)
        if key == "enter":
            self.flow = flows[self.choice]
        return key

    def wait_ask(self, options):
        """Frage (::: ask) beantworten; die Antwort gilt fuer when= der folgenden Bloecke.
        Ein (neues) Ergebnis der Konvertierung muss danach erst wieder entstehen."""
        key = self.wait_choice(options, self.answers.get(options))
        if key == "enter":
            self.answers[options] = options[self.choice]
            self.conv_result = None
        return key

    def wait_choice(self, options, current):
        """Eintrag mit Pfeiltasten waehlen (vorausgewaehlt: current, sonst der erste), ENTER
        bestaetigt (self.choice); liefert 'enter' oder 'back'."""
        self.choice = options.index(current) if current in options else 0
        self.hint = self.t("hint.choose")
        self.kb.flush()                     # Tasten von vorher nicht als Auswahl werten
        last = None
        try:
            while True:
                state = (self.choice, int((time.monotonic() - self.t0) * 2))
                if state != last:
                    self.draw()
                    last = state
                key = self.kb.poll()
                if self.too_small:          # nicht blind waehlen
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
        """Aufgabe mit ERLEDIGT bestaetigen (ENTER); liefert 'enter' oder 'back' (RUECKTASTE)."""
        self.menu = True
        self.hint = self.t("hint.confirm")
        self.kb.flush()                     # Tasten von vorher nicht als Antwort werten
        try:
            return self.wait_key(arrow=False)
        finally:
            self.menu = False
            self.hint = self.t("hint.nav")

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
            # zurueckgeblaettert: Seite sofort komplett zeigen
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
        """when= erfuellt: Ergebnis der Konvertierung oder Antwort auf eine Frage."""
        return entry["when"] in (None, self.conv_result, *self.answers.values())

    def visible(self, entry):
        return entry["kind"] == "page" and self.applies(entry)

    def run(self, start_step):
        """Titel, Begruessung mit Startmenue, dann der gewaehlte Ablauf. RUECKTASTE auf
        dessen erster Seite fuehrt zurueck ins Startmenue. --chapter N startet direkt
        im kompletten Ablauf."""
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
            start, forward = len(welcome) - 1, False    # zurueck: Startmenue sofort zeigen

    def play(self, script, i, forward=True, leave_back=True):
        """Spielt Seiten ab Index i; liefert 'done' oder, wenn leave_back und auf der
        ersten Seite RUECKTASTE gedrueckt wurde, 'back'."""
        while i < len(script):
            entry = script[i]
            if entry["kind"] == "convert":
                if self.applies(entry):
                    self.conv_result = self.convert_sounds()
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

    # ---- Konvertierung ----------------------------------------------------

    def start_conversion(self, names):
        conv = {"names": names, "progress": [0] * len(names), "active": 0,
                "failed": None, "skipped": set(), "phase": "", "hexline": ""}
        self.conv = conv
        self.stage = CONVERT
        self.hint = self.t("hint.wait")
        self.type_page(wrap_tokens(parse_markup(self.t("convert.intro")), TEXT_W))
        return conv

    def finish_conversion(self, conv, ok):
        """Liefert "ok", "partial" (fehlende Dateien uebersprungen) oder "fail"."""
        conv["active"] = None
        if ok:
            total = len(conv["names"])
            conv["phase"] = self.t("convert.done", n=total - len(conv["skipped"]), total=total)
        self.hint = self.t("hint.nav")
        self.draw()
        self.kb.flush()                     # Tasten waehrend der Umwandlung verwerfen
        if not ok:
            return "fail"
        return "partial" if conv["skipped"] else "ok"

    def convert_sounds(self):
        """Wandelt die gefundenen der 5 Klangdateien um (steps/convert.py), fehlende werden
        uebersprungen; liefert "ok", "partial" (mindestens eine fehlte) oder "fail" (keine
        gefunden oder eine unlesbar). Jede Datei wird erst umgewandelt (dauert meist nur Sekundenbruchteile), dann werden
        ihre echten Fortschrittsereignisse in REPLAY_SECONDS vorgespielt, damit man den
        Balken sieht."""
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
                self.sleep_poll(self.SKIP_SECONDS)  # lesbar stehen lassen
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
    SKIP_SECONDS = 0.4                      # so lange steht "ueberspringe ..." mindestens
    # Anteil an REPLAY_SECONDS je Phase; auch eine Phase aus nur einem Ereignis (Kuerzen,
    # Normalisieren) bleibt so lange genug stehen, um sie zu lesen
    PHASE_WEIGHT = {"decode": 6, "trim": 1, "normalize": 1, "write": 2}

    def replay(self, conv, i, events, src, name):
        """Spielt die Ereignisse einer Datei zeitlich gestreckt ab (Phase, Prozent, Hexdump).
        Fortschritt: Dekodieren 0..80 %, Kuerzen/Normalisieren 85 %, Schreiben 85..100 %."""
        runs = []                           # aufeinanderfolgende Ereignisse derselben Phase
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
                self.sleep_poll(0.03)           # Tasten waehrenddessen ignorieren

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
        """--simulate: nur der nerdige Ladebalken, keine echte Umwandlung."""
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
                self.sleep_poll(0.04)           # Tasten waehrenddessen ignorieren
            if not ok:
                break
        return self.finish_conversion(conv, ok)
