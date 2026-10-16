#!/usr/bin/env python3
"""roomie-Assistent (Prototyp).

Fuehrt den Benutzer im Stil von Pokemon Rot/Blau durch die Einrichtung der
roomie-Klangdateien. Inhalt laut roomie-assistant.txt.

Prototyp: nur Benutzerfuehrung und Designsprache, die Konvertierung wird
lediglich simuliert. Benoetigt nur die Python-Standardbibliothek (>= 3.8).

    python roomie-assistant.py [--tempo schnell|mittel|langsam]
                               [--farben grau|aus] [--kapitel 0-4] [--fehler]

Bedienung: ENTER = weiter, RUECKTASTE = eine Seite zurueck, STRG+C = beenden.
"""

import argparse
import os
import random
import shutil
import sys
import time
import traceback
from pathlib import Path

# --------------------------------------------------------------------------
# Layout (Bildschirm in Zeichen)
# --------------------------------------------------------------------------

W = 64              # Bildschirmbreite
H = 23              # Bildschirmhoehe (ohne Hinweiszeile darunter)
BOX_TOP = 0         # Gespraechsbalken am oberen Rand
BOX_H = 6
STAGE_TOP = 7       # Buehne: Maskottchen oder Infokasten
STAGE_H = 15
TEXT_W = W - 4      # Textbreite im Gespraechsbalken
TEXT_LINES = BOX_H - 2

TEMPO = {"schnell": 0.008, "mittel": 0.022, "langsam": 0.045}

STEP_TITLES = [
    "Hol' Dir Deine Lieblingsklänge!",
    "Formatiere Deine SD-Karte richtig!",
    "Konvertiere mit mir Deine Klänge ins richtige Format!",
    "Benenne die Klänge richtig!",
]

AUDIO_EXTENSIONS = {".mp3", ".wav", ".flac", ".ogg", ".aac", ".m4a"}
DEMO_FILES = ["klingel.mp3", "rufton.wav", "hallo.ogg", "nope.flac", "stups.m4a"]

HINT_NAV = "ENTER ► weiter   RÜCKTASTE ◄ zurück"
HINT_WAIT = "Bitte warten..."

# --------------------------------------------------------------------------
# Farben: grauer Hintergrund, schwarze Schrift
# --------------------------------------------------------------------------

RESET = "\x1b[0m"

# Pixelfarben des Maskottchens: (truecolor, 256-Farben-Index). "." = Hintergrund.
PALETTE = {
    ".": ((192, 192, 192), 250),
    "X": ((0, 0, 0), 16),
    "d": ((72, 72, 72), 238),
    "m": ((120, 120, 120), 243),
    "l": ((168, 168, 168), 248),
    "y": ((224, 224, 224), 253),
    "w": ((255, 255, 255), 231),
}
BLACK = PALETTE["X"]
GREY = PALETTE["."]


def make_grey_theme(truecolor):
    def sgr(fg, bg, bold=False):
        s = RESET + ("\x1b[1m" if bold else "")
        if truecolor:
            s += "\x1b[38;2;%d;%d;%dm\x1b[48;2;%d;%d;%dm" % (fg[0] + bg[0])
        else:
            s += "\x1b[38;5;%dm\x1b[48;5;%dm" % (fg[1], bg[1])
        return s

    normal = sgr(BLACK, GREY)
    inverse = sgr(GREY, BLACK, bold=True)
    theme = {
        "bg": normal, "frame": normal, "dim": normal, "full": normal,
        "empty": normal, "wipe": normal,
        "title": inverse, "hl": inverse,
        "hint": RESET + "\x1b[2m",
    }
    # Halbblock-Pixel: "p" + obere Pixelfarbe + untere Pixelfarbe
    for top, top_color in PALETTE.items():
        for bottom, bottom_color in PALETTE.items():
            theme["p" + top + bottom] = sgr(top_color, bottom_color)
    return theme


MONO_THEME = {
    "bg": RESET, "frame": RESET, "title": RESET + "\x1b[7m",
    "hl": RESET + "\x1b[7m", "dim": RESET + "\x1b[2m",
    "pixel": RESET,
    "full": RESET, "empty": RESET + "\x1b[2m", "wipe": RESET,
    "hint": RESET + "\x1b[2m",
}

# --------------------------------------------------------------------------
# Maskottchen als Pixel-Sprite (nach roomie-logo-small.png), 30x28 Pixel.
# Gezeichnet ist die linke Haelfte, die rechte entsteht durch Spiegeln.
# Je zwei Pixelzeilen ergeben eine Textzeile ("▀" mit Vorder-/Hintergrundfarbe).
# --------------------------------------------------------------------------

SPRITE_LEFT = [
    ".....XX........",
    ".....XlXX......",
    ".....XllmX.....",
    ".....XlllmX....",
    ".....XmllmX....",
    "......XmlmmXXXX",
    ".......XmmXllmm",
    "........XXlmmmm",
    ".......Xdmmmmmm",
    "......Xdmmmmmmm",
    "......XdmXXXXmm",
    "......XdXwwwwXm",
    ".....XdmXwXXwXm",
    ".....XdmXwXXwXm",
    ".....XdmXwwwwXm",
    ".....XdmmXXXXmm",
    ".....Xdmmmmmmmm",
    "....XXdmmXXXXXX",
    "...XlXdmmXlllll",
    "..XlmXdmmmXyyyy",
    ".XmmmXdmmmmXXXX",
    "XmmmdXdmmmmmmmm",
    "XmdXXXdllmmmmmm",
    ".XXX.Xdmlllmmmm",
    ".....Xdmmllllll",
    ".....Xddmmmllll",
    "......XddmmmmmX",
    ".......XXXXXXX.",
]
SPRITE_W = 2 * len(SPRITE_LEFT[0])
SPRITE_ROWS = len(SPRITE_LEFT) // 2


def sprite_pixels(blink, mouth_closed):
    rows = [list(r + r[::-1]) for r in SPRITE_LEFT]
    for y in (6, 7):                        # Glanzlicht nur oben links
        rows[y][SPRITE_W // 2:] = ["m" if c == "l" else c for c in rows[y][SPRITE_W // 2:]]

    def mirrored(y, x, color):
        rows[y][x] = color
        rows[y][SPRITE_W - 1 - x] = color

    if blink:
        for y in range(10, 16):
            for x in range(8, 14):
                mirrored(y, x, "m")
        for x in range(9, 13):
            mirrored(13, x, "X")
    if mouth_closed:
        for y in range(17, 21):
            for x in range(9, 15):
                mirrored(y, x, "m")
        mirrored(18, 9, "X")
        mirrored(19, 10, "X")
        for x in range(11, 15):
            mirrored(20, x, "X")
    return rows


# Schriftzug "roomie" als Pixel-Font (10 Pixel hoch = 5 Textzeilen)
GLYPHS = {
    "r": ["......", "......", "......", "XX.XXX", "XXXX..", "XX....",
          "XX....", "XX....", "XX....", "......"],
    "o": ["......", "......", "......", ".XXXX.", "XX..XX", "XX..XX",
          "XX..XX", "XX..XX", ".XXXX.", "......"],
    "m": ["..........", "..........", "..........", "XXXXXXXXX.", "XX..XX..XX",
          "XX..XX..XX", "XX..XX..XX", "XX..XX..XX", "XX..XX..XX", ".........."],
    "i": ["XX", "XX", "..", "XX", "XX", "XX", "XX", "XX", "XX", ".."],
    "e": ["......", "......", "......", ".XXXX.", "XX..XX", "XXXXXX",
          "XX....", "XX..XX", ".XXXX.", "......"],
}


def wordmark_pixels(text="roomie"):
    rows = ["".join(GLYPHS[ch][y] + "." for ch in text) + "." for y in range(10)]
    # Schlagschatten 1 Pixel nach rechts unten
    out = [list(r) for r in rows]
    for y in range(9):
        for x in range(len(rows[y]) - 1):
            if rows[y][x] == "X" and rows[y + 1][x + 1] == ".":
                out[y + 1][x + 1] = "m"
    return out

# --------------------------------------------------------------------------
# Text: **fett** / *kursiv* werden hervorgehoben, Umbruch wortweise
# --------------------------------------------------------------------------

def parse_markup(text, base="bg", highlight="hl"):
    tokens = []
    style = base
    i = 0
    while i < len(text):
        if text.startswith("**", i):
            style = highlight if style == base else base
            i += 2
        elif text[i] == "*":
            style = highlight if style == base else base
            i += 1
        else:
            tokens.append((text[i], style))
            i += 1
    return tokens


def wrap_tokens(tokens, width):
    paragraphs = [[]]
    for tok in tokens:
        if tok[0] == "\n":
            paragraphs.append([])
        else:
            paragraphs[-1].append(tok)

    lines = []
    for para in paragraphs:
        words, cur = [], []
        for tok in para:
            if tok[0] == " ":
                if cur:
                    words.append(cur)
                    cur = []
            else:
                cur.append(tok)
        if cur:
            words.append(cur)

        line = []
        for word in words:
            while len(word) > width:
                if line:
                    lines.append(line)
                    line = []
                lines.append(word[:width])
                word = word[width:]
            if not word:
                continue
            if not line:
                line = list(word)
            elif len(line) + 1 + len(word) <= width:
                space_style = line[-1][1] if line[-1][1] == word[0][1] else "bg"
                line.append((" ", space_style))
                line.extend(word)
            else:
                lines.append(line)
                line = list(word)
        lines.append(line)
    return lines


def plain(text, style="bg"):
    return [(ch, style) for ch in text]

# --------------------------------------------------------------------------
# Zeichenflaeche
# --------------------------------------------------------------------------

class Canvas:
    def __init__(self, width, height):
        self.width = width
        self.height = height
        self.chars = [[" "] * width for _ in range(height)]
        self.styles = [["bg"] * width for _ in range(height)]

    def put(self, row, col, text, style="bg"):
        self.put_tokens(row, col, plain(text, style))

    def put_tokens(self, row, col, tokens):
        if not 0 <= row < self.height:
            return
        for i, (ch, style) in enumerate(tokens):
            c = col + i
            if 0 <= c < self.width:
                self.chars[row][c] = ch
                self.styles[row][c] = style

    def fill_row(self, row, style):
        for c in range(self.width):
            self.styles[row][c] = style

    def box(self, top, left, height, width, title=None):
        self.put(top, left, "╔" + "═" * (width - 2) + "╗", "frame")
        for r in range(top + 1, top + height - 1):
            self.put(r, left, "║" + " " * (width - 2) + "║", "frame")
            self.put(r, left + 1, " " * (width - 2), "bg")
        self.put(top + height - 1, left, "╚" + "═" * (width - 2) + "╝", "frame")
        if title:
            self.put(top, left + 2, " %s " % title, "title")

    def render(self, theme):
        out = []
        for r in range(self.height):
            cur = None
            parts = []
            for c in range(self.width):
                style = self.styles[r][c]
                if style != cur:
                    parts.append(theme[style])
                    cur = style
                parts.append(self.chars[r][c])
            parts.append(RESET + "\x1b[K")
            out.append("".join(parts))
        return "\x1b[H" + "\n".join(out)

# --------------------------------------------------------------------------
# Tastatur (ohne Blockieren, Windows + Linux/macOS)
# --------------------------------------------------------------------------

class Keyboard:
    def __enter__(self):
        if os.name == "nt":
            import msvcrt
            self._msvcrt = msvcrt
        else:
            import termios
            import tty
            self._termios = termios
            self._fd = sys.stdin.fileno()
            self._old = termios.tcgetattr(self._fd)
            tty.setcbreak(self._fd)
        return self

    def __exit__(self, *exc):
        if os.name != "nt":
            self._termios.tcsetattr(self._fd, self._termios.TCSADRAIN, self._old)

    def poll(self):
        """'enter', 'back', 'key' oder None, falls nichts gedrueckt wurde."""
        if os.name == "nt":
            if not self._msvcrt.kbhit():
                return None
            data = self._msvcrt.getwch()
            if data in ("\x00", "\xe0"):        # Pfeil-/Funktionstasten
                self._msvcrt.getwch()
                return "key"
        else:
            import select
            ready, _, _ = select.select([self._fd], [], [], 0)
            if not ready:
                return None
            data = os.read(self._fd, 1).decode(errors="ignore")
            if data == "\x1b":                  # Escape-Sequenz (Pfeiltasten usw.)
                while select.select([self._fd], [], [], 0)[0]:
                    os.read(self._fd, 64)
                return "key"
        if data == "\x03":
            raise KeyboardInterrupt
        if data in ("\x08", "\x7f"):
            return "back"
        if data in ("\r", "\n", " "):
            return "enter"
        return "key"

    def flush(self):
        """Verwirft Tasten, die waehrend einer Animation gedrueckt wurden."""
        while self.poll():
            pass


class Screen:
    """Alternativer Bildschirmpuffer, Cursor aus; beim Beenden alles zurueck."""

    def __enter__(self):
        sys.stdout.write("\x1b[?1049h\x1b[?25l\x1b[2J")
        sys.stdout.flush()
        return self

    def __exit__(self, *exc):
        sys.stdout.write(RESET + "\x1b[2J\x1b[?25h\x1b[?1049l")
        sys.stdout.flush()


def enable_vt_mode():
    if os.name != "nt":
        return True
    import ctypes
    kernel32 = ctypes.windll.kernel32
    handle = kernel32.GetStdHandle(-11)
    mode = ctypes.c_uint32()
    if not kernel32.GetConsoleMode(handle, ctypes.byref(mode)):
        return False
    return bool(kernel32.SetConsoleMode(handle, mode.value | 0x0004))


def supports_truecolor():
    return os.name == "nt" or os.environ.get("COLORTERM", "") in ("truecolor", "24bit")


def find_sound_files():
    here = Path(__file__).resolve().parent
    found = sorted(p.name for p in here.iterdir()
                   if p.is_file() and p.suffix.lower() in AUDIO_EXTENSIONS)
    if len(found) == 5:
        return found, False
    return DEMO_FILES, True

# --------------------------------------------------------------------------
# Inhalt (siehe roomie-assistant.txt) als Folge einzelner Seiten
# --------------------------------------------------------------------------

MASCOT = ("mascot",)
CONVERT = ("convert",)


def lists(*boxes):
    return ("lists", boxes)


SOUNDS = ("5 KLANGDATEIEN", [
    "Klang für einen eingehenden Anruf (Spieldauer <3 Minuten)",
    "Klang für ausgehenden Anruf (Spieldauer <3 Minuten)",
    "Kurzer Klang nach Hochfahren (Spieldauer ca. 1 Sekunde)",
    "Kurzer Klang beim Ablehnen (Spieldauer ca. 1 Sekunde)",
    "Kurzer Klang für \"Anstupser\" (Spieldauer <5 Sekunden)",
], True)

FORMAT_STEPS = ("SD-KARTE FORMATIEREN", [
    "Verbinde das Kartenlesegerät mit Deinem Computer",
    "Stecke die SD-Karte in das Kartenlesegerät",
    "Klicke im Datei-Explorer unter \"Dieser PC\" mit Rechtsklick auf die SD-Karte",
    "Klicke auf *Formatieren*",
    "Wähle als Dateisystem *FAT32* und lass alle anderen Optionen unverändert",
    "Wenn Du möchtest: Vergib eine *Volumenbezeichnung* Deiner Wahl",
    "Klicke auf *Starten* und warte, bis die Formatierung abgeschlossen ist",
    "Entferne die SD-Karte aus dem Kartenlesegerät",
], True)

RAW_NAMES = ("DATEINAMEN", [
    "Klang für einen eingehenden Anruf: **in.raw**",
    "Klang für ausgehenden Anruf: **out.raw**",
    "Kurzer Klang nach Hochfahren: **startup.raw**",
    "Kurzer Klang beim Ablehnen: **reject.raw**",
    "Kurzer Klang für \"Anstupser\": **notify.raw**",
], True)


class Script:
    """Baut die lineare Seitenfolge; jede Seite = ein Gespraechsbalken voll Text."""

    def __init__(self):
        self.entries = []

    def say(self, step, stage, *texts, when=None, end=False, finished=False):
        for text in texts:
            lines = wrap_tokens(parse_markup(text), TEXT_W)
            for k in range(0, len(lines), TEXT_LINES):
                self.entries.append({"kind": "page", "step": step, "stage": stage,
                                     "lines": lines[k:k + TEXT_LINES], "wipe": False,
                                     "when": when, "end": False, "finished": finished})
        if end:
            self.entries[-1]["end"] = True

    def chapter(self, step):
        self.say(step, ("card", step), "%d. Schritt: %s" % (step, STEP_TITLES[step - 1]))
        self.entries[-1]["wipe"] = True

    def convert(self, step):
        self.entries.append({"kind": "convert", "step": step})


def build_script():
    s = Script()

    s.say(0, MASCOT,
          "Hey! Ich bin dein roomie-Assistent! Ich helfe Dir, Deine Lieblingsklänge "
          "vorzubereiten, damit Dein roomie diese lesen und abspielen kann!",
          "Den allerersten Schritt hast Du bereits erfolgreich absolviert: Dieses Skript "
          "mithilfe von Python auszuführen. Gut gemacht!")
    s.say(0, lists(("DAS BRAUCHST DU", [
        "2x fertig aufgebaute roomies inkl. USB-Kabel",
        "2x SD-Karte mit mindestens 128 MB",
        "1x Kartenlesegerät für Computer",
    ], False)), "Um loszulegen, brauchst Du Folgendes:")
    s.say(0, lists(("DEINE 4 SCHRITTE", ["Schritt: " + t for t in STEP_TITLES], True)),
          "Die folgenden Schritte müssen wir jetzt noch zusammen erledigen, damit Du Dein "
          "roomie verwenden kannst:")
    s.say(0, MASCOT,
          "Lass' uns mit Schritt 1 beginnen! Mit ENTER kannst Du Dich durch diesen "
          "Assistenten klicken.")

    s.chapter(1)
    s.say(1, MASCOT,
          "Als Erstes musst Du Dir ein paar Klänge besorgen, damit roomie diese abspielen "
          "kann. Im Internet findest Du beispielsweise kostenfreie Klangdateien zur freien "
          "Nutzung. Bitte verstoße hierbei nicht gegen rechtliche Vorgaben wie "
          "beispielsweise das Urheberrecht.")
    s.say(1, lists(SOUNDS),
          "Insgesamt brauchst Du **5 Klangdateien** mit folgenden Spieldauern:")
    s.say(1, lists(("ERLAUBTE FORMATE", ["MP3", "WAV", "FLAC", "OGG", "AAC", "M4A"], False)),
          "Achte darauf, dass die Klangdateien in einem der folgenden Formate vorliegen: "
          "**MP3, WAV, FLAC, OGG, AAC, M4A**.")
    s.say(1, MASCOT,
          "Wenn Du roomie zum ersten Mal einrichtest, wirst Du an dieser Stelle vermutlich "
          "einige Zeit brauchen, bis Du die richtigen Klänge gefunden hast. In diesem Fall "
          "schließ einfach das Fenster und starte den roomie-Assistenten nochmal neu, wenn "
          "Du so weit bist.")
    s.say(1, lists(SOUNDS),
          "Drücke ENTER, sobald Du alle 5 Klänge als Dateien auf Deinem Computer bereit "
          "hast.")

    s.chapter(2)
    s.say(2, MASCOT,
          "Super! Deine Klangdateien hast Du also bereits ausgesucht und als Dateien "
          "verfügbar.",
          "Als Nächstes musst Du die SD-Karten formatieren. Dies stellt sicher, dass Dein "
          "roomie und die SD-Karten die gleiche Sprache sprechen.")
    s.say(2, lists(FORMAT_STEPS),
          "Befolge die nachfolgenden Schritte für beide SD-Karten:",
          "Drücke ENTER, sobald Du beide SD-Karten erfolgreich formatiert hast.")

    s.chapter(3)
    s.say(3, lists(("ZIELFORMAT", [".raw", "PCM", "signed 16-bit", "mono"], False)),
          "Du hast beide SD-Karten erfolgreich formatiert, gut gemacht! Jetzt wird es noch "
          "ein bisschen technischer: Deine Klangdateien kann roomie leider noch nicht lesen, "
          "roomie benötigt die Klangdateien nämlich im folgenden Format:")
    s.say(3, MASCOT,
          "Aber keine Angst: Du brauchst die Klangdateien nicht selbst in *dieses* Format "
          "konvertieren - die Umwandlung mache ich jetzt für Dich.",
          "Falls Du aber ein Profi bist, verwende gerne ein Audiobearbeitungsprogramm wie "
          "beispielsweise *Audacity* und wandle die Klangdateien selbst um. Bearbeite die "
          "Audiodateien so, dass sich die maximale Lautstärke jeder Klangdatei bei ca. "
          "50%-60% des maximalen Wertebereichs befindet.")
    s.say(3, lists(("VORBEREITUNG", [
        "Lege Deine 5 Klangdateien im selben Ordner wie diesen Assistenten ab. Der "
        "Dateiname der einzelnen Dateien ist erst mal egal.",
        "Achte bitte darauf, dass sich außer den 5 Klangdateien und diesem Assistenten "
        "keine weiteren Inhalte und Dateien im Ordner befinden.",
    ], True)),
          "Wenn ich die Umwandlung für Dich erledigen soll, befolge die nachfolgenden "
          "Schritte:",
          "Drücke ENTER, sobald Du damit fertig bist.")
    s.convert(3)
    s.say(3, CONVERT,
          "Super! Das hat geklappt. Drücke ENTER, um mit dem letzten Schritt fortzufahren.",
          when="ok")
    s.say(3, CONVERT,
          "Schade! Das hat nicht geklappt. Bitte prüfe nochmal, ob Deine Klangdateien die "
          "besprochenen Voraussetzungen erfüllen. Drücke ENTER, um mich zu beenden. Starte "
          "mich dann bitte nochmal neu.",
          when="fail", end=True)

    s.chapter(4)
    s.say(4, MASCOT,
          "Fast geschafft! In diesem Ordner findest Du nun fünf weitere Klangdateien, die "
          "ich für Dich erstellt habe.")
    s.say(4, lists(RAW_NAMES),
          "Damit ich Deine Klangdateien den jeweiligen Funktionen zuordnen kann, müssen sie "
          "ganz bestimmte Namen besitzen:")
    s.say(4, lists(RAW_NAMES, ("SO GEHT'S", [
        "Wechsle im Datei-Explorer in die Detailansicht: Klicke oben auf *Ansicht*, dann "
        "auf *Details*",
        "Finde die von mir erzeugten Klangdateien im Format *.raw* und benenne diese wie "
        "beschrieben um.",
        "Kopiere die Klangdateien im .raw-Format auf beide SD-Karten",
    ], False)), "Drücke ENTER, sobald Du damit fertig bist.")

    s.say(4, MASCOT,
          "Herzlichen Glückwunsch! Auf Deinen SD-Karten sollten sich nun jeweils "
          "5 Klangdateien im .raw-Format befinden.",
          "Stecke die beiden SD-Karten in Deine beiden roomies. Folge für die weitere "
          "Inbetriebnahme den Anweisungen der Comic-Anleitung!",
          "Viel Spaß mit roomie!",
          finished=True, end=True)
    return s.entries

# --------------------------------------------------------------------------
# Der Assistent
# --------------------------------------------------------------------------

class Assistant:
    def __init__(self, keyboard, theme, char_delay, simulate_failure):
        self.kb = keyboard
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
        self.hint = HINT_NAV
        self.last_size = None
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
        if size.columns < W or size.lines < H + 1:
            sys.stdout.write("\x1b[H" + RESET + "Fenster zu klein! Bitte auf mindestens "
                             "%dx%d Zeichen vergrößern (aktuell %dx%d)."
                             % (W, H + 1, size.columns, size.lines))
            sys.stdout.flush()
            return
        cv = (compose or self.compose)()
        sys.stdout.write(cv.render(self.theme))
        sys.stdout.flush()

    def new_canvas(self, hint=None):
        cv = Canvas(W, H + 1)
        cv.fill_row(H, "hint")
        cv.put(H, 1, hint or self.hint, "hint")
        cv.put(H, W - 18, "STRG+C ► beenden", "hint")
        return cv

    def compose(self):
        cv = self.new_canvas()

        cv.box(BOX_TOP, 0, BOX_H, W, "ROOMIE-ASSISTENT")
        if self.finished:
            right = "FERTIG! [■■■■]"
        elif self.step:
            right = "SCHRITT %d/4 [%s%s]" % (self.step, "■" * self.step, "·" * (4 - self.step))
        else:
            right = "WILLKOMMEN"
        cv.put(BOX_TOP, W - 4 - len(right), " %s " % right, "title")
        remaining = self.reveal
        for i, line in enumerate(self.page):
            cv.put_tokens(BOX_TOP + 1 + i, 2, line[:max(0, remaining)])
            remaining -= len(line)
        if self.arrow:
            cv.put(BOX_TOP + BOX_H - 1, W - 3, "▼", "frame")

        kind = self.stage[0]
        if kind == "mascot":
            self.draw_mascot(cv, STAGE_TOP + self.bounce_offset())
        elif kind == "lists":
            self.draw_lists(cv, self.stage[1])
        elif kind == "card":
            self.draw_card(cv, self.stage[1])
        elif kind == "convert":
            self.draw_convert(cv, self.conv)
        elif kind == "wipe":
            for r in range(self.stage[1]):
                cv.put(STAGE_TOP + r, 0, "▓" * W, "wipe")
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
        pixels = sprite_pixels(self.blinking(), self.talk)
        self.draw_pixels(cv, top, (W - SPRITE_W) // 2, pixels)

    def draw_lists(self, cv, boxes_spec):
        width = W - 4
        boxes = []
        for title, items, numbered in boxes_spec:
            body = []
            for n, item in enumerate(items, 1):
                prefix = "%d. " % n if numbered else "► "
                wrapped = wrap_tokens(parse_markup(item), width - 4 - len(prefix))
                for j, line in enumerate(wrapped):
                    lead = prefix if j == 0 else " " * len(prefix)
                    body.append(plain(lead, "dim") + line)
            boxes.append((title, body))
        total = sum(len(body) + 2 for _, body in boxes)
        row = STAGE_TOP + max(0, (STAGE_H - total) // 2)
        for title, body in boxes:
            cv.box(row, 2, len(body) + 2, width, title)
            for i, line in enumerate(body):
                cv.put_tokens(row + 1 + i, 4, line)
            row += len(body) + 2

    def draw_card(self, cv, step):
        width = W - 4
        top = STAGE_TOP + (STAGE_H - 8) // 2
        cv.box(top, 2, 8, width)
        label = " %d. SCHRITT " % step
        cv.put(top + 2, (W - len(label)) // 2, label, "title")
        title = STEP_TITLES[step - 1]
        cv.put(top + 4, (W - len(title)) // 2, title)
        badges = "  ".join("■" if n <= step else "·" for n in range(1, 5))
        cv.put(top + 6, (W - len(badges)) // 2, badges, "dim")

    def draw_convert(self, cv, conv):
        if conv is None:
            return
        width = W - 4
        lines = []
        for i, name in enumerate(conv["names"]):
            marker = "►" if conv["active"] == i else " "
            filled = conv["progress"][i] * 16 // 100
            line = plain("%s%d. %-16.16s KONV:" % (marker, i + 1, name))
            line += plain("[") + plain("█" * filled, "full") + plain("░" * (16 - filled), "empty")
            line += plain("] ")
            if conv["failed"] == i:
                line += plain("FEHLER", "hl")
            else:
                line += plain("%3d%%" % conv["progress"][i])
            lines.append(line)
        lines.append([])
        lines.append(plain("> " + conv["phase"]))
        lines.append(plain(conv["hexline"], "dim"))

        top = STAGE_TOP + (STAGE_H - len(lines) - 2) // 2
        cv.box(top, 2, len(lines) + 2, width, "KONVERTIERUNG · SIMULATION")
        for i, line in enumerate(lines):
            cv.put_tokens(top + 1 + i, 4, line)

    def compose_title(self):
        cv = self.new_canvas("ENTER ► starten")
        logo = wordmark_pixels()
        self.draw_pixels(cv, 1, (W - len(logo[0])) // 2, logo)
        subtitle = "~ Assistenten-Edition ~"
        cv.put(7, (W - len(subtitle)) // 2, subtitle, "dim")
        self.draw_mascot(cv, 8)
        if int((time.monotonic() - self.t0) * 2) % 2 == 0:
            press = "► DRÜCKE ENTER ◄"
            cv.put(22, (W - len(press)) // 2, press, "bg")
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
        if forward and entry["wipe"]:
            self.page = []
            for k in range(STAGE_H + 1):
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
        script = build_script()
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
        self.hint = HINT_WAIT
        self.type_page(wrap_tokens(parse_markup("Ich wandle jetzt Deine Klänge um. "
                                                "Bitte warten..."), TEXT_W))
        ok = True
        offset = 0
        for i, name in enumerate(names):
            conv["active"] = i
            while conv["progress"][i] < 100:
                p = min(100, conv["progress"][i] + random.randint(2, 7))
                conv["progress"][i] = p
                if p < 20:
                    conv["phase"] = "dekodiere %s ..." % name
                elif p < 45:
                    conv["phase"] = "resample -> 16000 Hz"
                elif p < 65:
                    conv["phase"] = "downmix -> mono"
                elif p < 85:
                    conv["phase"] = "normalisiere Spitzenpegel -> ~55 %"
                else:
                    conv["phase"] = "schreibe PCM s16le -> .raw"
                offset += 16
                conv["hexline"] = "%06x: " % offset + " ".join(
                    "%02x" % random.randrange(256) for _ in range(16))
                if self.simulate_failure and i == 2 and p >= 60:
                    conv["failed"] = i
                    conv["phase"] = "Abbruch: %s nicht lesbar" % name
                    ok = False
                    break
                self.draw()
                self.sleep_poll(0.04)           # Tasten waehrenddessen ignorieren
            if not ok:
                break
        conv["active"] = None
        if ok:
            conv["phase"] = "fertig: %d/%d Dateien -> *.raw" % (len(names), len(names))
        self.hint = HINT_NAV
        self.draw()
        self.kb.flush()
        return ok


def main():
    parser = argparse.ArgumentParser(description="roomie-Assistent (Prototyp)")
    parser.add_argument("--tempo", choices=TEMPO, default="mittel",
                        help="Textgeschwindigkeit (Standard: mittel)")
    parser.add_argument("--farben", choices=("grau", "aus"),
                        default="aus" if os.environ.get("NO_COLOR") else "grau",
                        help="Farbschema (Standard: grau)")
    parser.add_argument("--kapitel", type=int, choices=range(5), default=0,
                        help="direkt bei Schritt N beginnen (0 = Begrüßung)")
    parser.add_argument("--fehler", action="store_true",
                        help="fehlgeschlagene Konvertierung simulieren")
    args = parser.parse_args()

    if not (sys.stdin.isatty() and sys.stdout.isatty()):
        print("Bitte starte den roomie-Assistenten direkt in einem Terminal-Fenster.")
        return 1
    if not enable_vt_mode():
        print("Dieses Terminal unterstützt keine Farben/Animationen (Windows 10 oder neuer "
              "benötigt).")
        return 1

    theme = make_grey_theme(supports_truecolor()) if args.farben == "grau" else MONO_THEME
    try:
        with Keyboard() as kb, Screen():
            Assistant(kb, theme, TEMPO[args.tempo], args.fehler).run(args.kapitel)
    except KeyboardInterrupt:
        print("Bis bald! Starte mich einfach nochmal, wenn Du weitermachen möchtest.")
        return 130
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception:
        traceback.print_exc()
        if os.name == "nt":             # per Doppelklick gestartet: Fenster offen lassen
            input("\nDrücke ENTER zum Beenden.")
        sys.exit(1)
