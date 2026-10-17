"""Kapiteltexte (siehe i18n/content) als Folge einzelner Seiten."""

from .ui.canvas import parse_markup, wrap_tokens
from .ui.layout import TEXT_LINES, TEXT_W

MASCOT = ("mascot",)
CONVERT = ("convert",)


def lists(*boxes):
    return ("lists", boxes)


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

    def chapter(self, step, heading):
        self.say(step, ("card", step), heading)
        self.entries[-1]["wipe"] = True

    def convert(self, step):
        self.entries.append({"kind": "convert", "step": step})


def build_script(locale):
    s = Script()
    step = 0
    for chapter in locale.chapters:
        if chapter.title:
            step += 1
            s.chapter(step, locale.ui("chapter.heading", n=step, title=chapter.title)
                      + "\n" + locale.ui("chapter.start_hint"))
        for block in chapter.blocks:
            if block.stage == "run":
                s.convert(step)
                continue
            if block.stage in ("lists", "task"):
                # in einem task-Block ist nur der letzte Kasten die Aufgabe, darueber: Info
                last = len(block.boxes) - 1
                stage = lists(*((box.title, box.items, box.numbered,
                                 block.stage == "task" and k == last, box.notes)
                                for k, box in enumerate(block.boxes)))
            elif block.stage == "convert":
                stage = CONVERT
            else:
                stage = MASCOT
            s.say(step, stage, *block.texts, when=block.when, end=block.end,
                  finished=block.finished)
    return s.entries
