"""Chapter texts (see i18n/content) as a sequence of single pages."""

from .ui.canvas import parse_markup, wrap_tokens
from .ui.layout import TEXT_LINES, TEXT_W

MASCOT = ("mascot",)
CONVERT = ("convert",)
FLASH = ("flash",)
CHECK = ("check",)
CHOOSE = ("choose",)


def lists(*boxes):
    return ("lists", boxes)


class Script:
    """Builds the linear page sequence; one page = one dialog box full of text."""

    def __init__(self):
        self.entries = []

    def say(self, step, stage, *texts, when=None, end=False, finished=False, confirm_w=None,
            choose=False, ask=None):
        """confirm_w: the last page ends with the ERLEDIGT box; its text is wrapped narrow
        enough not to run under the box. ask: ids of the answers; the last page shows the
        menu of a question."""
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
        if choose:                          # the last page shows the start menu
            self.entries[-1]["choose"] = True
        if ask:
            self.entries[-1]["ask"] = ask

    def chapter(self, step, title):
        """Step card: a page without text, only the card."""
        self.say(step, ("card", step, title), "")
        self.entries[-1]["wipe"] = True

    def run(self, step, action, when=None):
        """Runs an action ("convert", "flash", "check"); its result is the when= condition
        after it."""
        self.entries.append({"kind": "run", "action": action, "step": step, "when": when})


def menu_width(locale):
    """Width of the ERLEDIGT box: frame, "► ", label, space."""
    return 2 + 2 + len(locale.ui("choice.done")) + 1


def build_script(locale, flow="full"):
    """Page sequence of a flow (content.FLOWS), steps numbered per flow;
    flow=None: the welcome, which ends with the start menu."""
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
                s.run(step, block.action, block.when)
                continue
            if block.stage in ("lists", "task"):
                # in a task block only the last box is the task; the ones above are info
                last = len(block.boxes) - 1
                stage = lists(*((box.title, box.items, box.numbered,
                                 block.stage == "task" and k == last, box.notes)
                                for k, box in enumerate(block.boxes)))
            elif block.stage == "convert":
                stage = CONVERT
            elif block.stage == "flash":
                stage = FLASH
            elif block.stage == "check":
                stage = CHECK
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
        entry["total"] = step               # number of steps in this flow
    return s.entries
