"""Kapiteltexte (siehe i18n/content) als Folge einzelner Seiten."""

from .ui.canvas import parse_markup, wrap_tokens
from .ui.layout import TEXT_LINES, TEXT_W

MASCOT = ("mascot",)
CONVERT = ("convert",)
CHOOSE = ("choose",)


def lists(*boxes):
    return ("lists", boxes)


class Script:
    """Baut die lineare Seitenfolge; jede Seite = ein Gespraechsbalken voll Text."""

    def __init__(self):
        self.entries = []

    def say(self, step, stage, *texts, when=None, end=False, finished=False, confirm_w=None,
            choose=False, ask=None):
        """confirm_w: letzte Seite endet mit dem ERLEDIGT-Kasten; ihr Text wird so schmal
        umgebrochen, dass er nicht unter den Auswahlkasten laeuft. ask: ids der Antworten,
        die letzte Seite zeigt das Auswahlmenue einer Frage."""
        for n, text in enumerate(texts, 1):
            width = confirm_w if confirm_w and n == len(texts) else TEXT_W
            lines = wrap_tokens(parse_markup(text), width)
            for k in range(0, len(lines), TEXT_LINES):
                self.entries.append({"kind": "page", "step": step, "stage": stage,
                                     "lines": lines[k:k + TEXT_LINES], "wipe": False,
                                     "when": when, "end": False, "finished": finished,
                                     "confirm": False, "choose": False, "ask": None})
        if end:
            self.entries[-1]["end"] = True
        if confirm_w:
            self.entries[-1]["confirm"] = True
        if choose:                          # letzte Seite zeigt das Startmenue
            self.entries[-1]["choose"] = True
        if ask:
            self.entries[-1]["ask"] = ask

    def chapter(self, step, title):
        """Schrittkarte: eine Seite ohne Text, nur die Karte."""
        self.say(step, ("card", step, title), "")
        self.entries[-1]["wipe"] = True

    def convert(self, step, when=None):
        self.entries.append({"kind": "convert", "step": step, "when": when})


def menu_width(locale):
    """Breite des ERLEDIGT-Kastens: Rahmen, "► ", Beschriftung, Leerzeichen."""
    return 2 + 2 + len(locale.ui("choice.done")) + 1


def build_script(locale, flow="full"):
    """Seitenfolge eines Ablaufs (content.FLOWS), Schritte je Ablauf durchgezaehlt;
    flow=None: die Begruessung, sie endet mit dem Startmenue."""
    s = Script()
    confirm_w = TEXT_W - menu_width(locale) - 1
    chapters = locale.flow_chapters(flow)
    step = 0
    for chapter in chapters:
        if chapter.title:
            step += 1
            s.chapter(step, chapter.title)
        for block in chapter.blocks:
            if block.only and flow not in block.only:
                continue
            if block.stage == "run":
                s.convert(step, block.when)
                continue
            if block.stage in ("lists", "task"):
                # in einem task-Block ist nur der letzte Kasten die Aufgabe, darueber: Info
                last = len(block.boxes) - 1
                stage = lists(*((box.title, box.items, box.numbered,
                                 block.stage == "task" and k == last, box.notes)
                                for k, box in enumerate(block.boxes)))
            elif block.stage == "convert":
                stage = CONVERT
            elif block.stage == "choose":
                stage = CHOOSE
            elif block.stage == "ask":
                stage = ("ask", block.boxes[0].title, tuple(label for _, label in block.options))
            else:
                stage = MASCOT
            s.say(step, stage, *block.texts, when=block.when, end=block.end,
                  finished=block.finished,
                  confirm_w=confirm_w if block.stage == "task" else None,
                  choose=block.stage == "choose",
                  ask=tuple(key for key, _ in block.options) or None)
    for entry in s.entries:
        entry["total"] = step               # Anzahl Schritte dieses Ablaufs
    return s.entries
