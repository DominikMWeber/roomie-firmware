r"""Reads the chapter texts (locales/<lang>/NN_*.md, one file per chapter).

Format (a small Markdown subset):

    <!-- comment, ignored -->
    # Chapter title                (missing in chapter 0 = welcome)

    ::: mascot                     one block = one dialog-box section with a stage
    First text. The lines of a paragraph are joined with spaces.

    Second text, starts on a new page. A "\" at the end of a line\
    forces a line break on the same page.
    :::

    ::: lists                      info boxes on the stage, text after "---"
    ## BOX TITLE {#id}             {#id} optional: reuse the box later
    1. numbered item               (or "- item" for bullets)
    > note                         paragraph without bullet/checkbox below the items
    ## {#id}                       reused box (no items; notes allowed)
    ---
    Text.
    :::

    ::: task                       like lists, but the last box is drawn as the task
    ## BOX TITLE                   (double frame, "AUFGABE: " title, checkboxes), boxes
    - item                         above it as info; for everything the user has to do.
    ---                            The page ends with "Wenn ..., wähle ERLEDIGT.", then
    Jetzt bist Du dran: ...\       the ERLEDIGT box opens for confirmation.
    Wenn Du ... hast, wähle ERLEDIGT.
    :::

    ::: choose                     menu of the flows (FLOWS) on the stage; only in WELCOME
    ::: ask                        question with a menu on the stage (like the start menu):
    ## MENU TITLE                  one box, items "- id: label". Each id is then a
    - nopro: Ich bin kein Profi    condition for when= in the same chapter, e.g.
    - pro: Ich bin ein Profi       "::: task when=pro" (shown only after that answer;
    ---                            also works for "::: run convert when=nopro").
    Question text.
    ::: convert when=ok            conversion stage; when=ok|partial|fail
    ::: flash when=ok              flasher stage (progress box of the last flash run)
    ::: check when=ok              stage of the check for the 5 .raw files
    ::: mascot finished end        finished = final screen, end = ENTER quits
    ::: run convert                runs the conversion (block without content); also
                                   "::: run flash" (flashes the firmware) and
                                   "::: run check" (are all 5 .raw files there?)
    ::: mascot only=full           block only in these flows (comma list, see FLOWS)

The box id "steps" is predefined: the chapter titles of the full flow.
"""

import re
from dataclasses import dataclass, field

STAGES = ("mascot", "lists", "task", "choose", "ask", "convert", "flash", "check", "run")
ACTIONS = ("convert", "flash", "check")
WHEN = ("ok", "partial", "fail")   # conversion result; partial = files were missing
STEPS_ID = "steps"

# welcome with the start menu; belongs to no flow
WELCOME = "00_welcome"
# Flows in start-menu order: chapters (file names without .md) per flow.
# Chapters without a title (intro) don't count as a step.
FLOWS = {
    "full": ("00_intro_full", "01_sounds", "02_sd_card", "03_convert", "04_copy", "05_flash"),
    # another roomie: the .raw files from the first run are reused (04_copy checks them)
    "next": ("00_intro_next", "02_sd_card", "04_copy", "05_flash"),
    "flash": ("05_flash",),
    "convert": ("03_convert",),
}

_COMMENT = re.compile(r"<!--.*?-->", re.S)
_BOX = re.compile(r"^##\s*(.*?)\s*(?:\{#([\w-]+)\})?\s*$")
_NUMBERED = re.compile(r"^\d+\.\s+(.*)$")
_OPTION = re.compile(r"^(\w+):\s+(.+)$")


class ContentError(ValueError):
    pass


@dataclass
class Box:
    title: str
    items: list
    numbered: bool
    ref: str = None             # set: the items come from the box with this id
    notes: list = field(default_factory=list)   # "> note" lines below the items, per occurrence


@dataclass
class Block:
    stage: str
    boxes: list = field(default_factory=list)
    texts: list = field(default_factory=list)
    when: str = None
    end: bool = False
    finished: bool = False
    action: str = None
    only: tuple = ()            # empty: in all flows, otherwise only in these
    options: list = field(default_factory=list)     # ::: ask: [(id, label), ...]


@dataclass
class Chapter:
    title: str
    blocks: list
    name: str = ""              # file name without .md, e.g. "03_convert" (see FLOWS)


def parse_chapter(text, source="<text>"):
    lines = _COMMENT.sub(lambda m: "\n" * m.group().count("\n"), text).split("\n")
    title = None
    blocks = []
    block = None
    block_line = 0
    in_boxes = False
    para = []
    conditions = set(WHEN)      # allowed when= values; ::: ask adds its ids

    def fail(lineno, msg):
        raise ContentError("%s:%d: %s" % (source, lineno, msg))

    def end_para():
        if para:
            text = para[0]
            for line in para[1:]:
                if text.endswith("\\"):
                    text = text[:-1].rstrip() + "\n" + line
                else:
                    text += " " + line
            block.texts.append(text.rstrip("\\").rstrip())
            para.clear()

    for lineno, raw in enumerate(lines, 1):
        line = raw.strip()
        if block is None:
            if not line:
                continue
            if line.startswith("# ") and title is None and not blocks:
                title = line[2:].strip()
            elif line.startswith(":::"):
                block, in_boxes = parse_opener(line[3:].split(), conditions,
                                               lambda m: fail(lineno, m))
                block_line = lineno
            else:
                fail(lineno, "Text außerhalb eines ':::'-Blocks")
            continue

        if line == ":::":
            end_para()
            if in_boxes:
                fail(lineno, "'---' fehlt vor dem Text")
            if block.stage == "run" and (block.texts or block.boxes):
                fail(lineno, "'::: run' darf keinen Inhalt haben")
            if block.stage != "run" and not block.texts:
                fail(lineno, "Block ohne Text")
            if block.stage == "ask":
                parse_options(block, lambda m: fail(lineno, m))
                conditions.update(key for key, _ in block.options)
            blocks.append(block)
            block = None
        elif in_boxes:
            parse_box_line(block, line, lambda m: fail(lineno, m))
            if line == "---":
                if not block.boxes:
                    fail(lineno, "'::: %s' ohne Kasten" % block.stage)
                in_boxes = False
        elif not line:
            end_para()
        else:
            para.append(line)

    if block is not None:
        fail(block_line, "':::' fehlt am Ende des Blocks")
    return Chapter(title, blocks)


def parse_opener(words, conditions, fail):
    if not words or words[0] not in STAGES:
        fail("unbekannter Block, erlaubt: %s" % ", ".join(STAGES))
    block = Block(words[0])
    for word in words[1:]:
        if block.stage == "run" and block.action is None and word in ACTIONS:
            block.action = word
        elif word.startswith("when=") and word[5:] in conditions:
            block.when = word[5:]
        elif word == "end":
            block.end = True
        elif word == "finished":
            block.finished = True
        elif word.startswith("only=") and set(word[5:].split(",")) <= set(FLOWS):
            block.only = tuple(word[5:].split(","))
        else:
            fail("unbekannte Option '%s'" % word)
    if block.stage == "run" and block.action is None:
        fail("'::: run' braucht eine Aktion: %s" % ", ".join(ACTIONS))
    return block, block.stage in ("lists", "task", "ask")


def parse_options(block, fail):
    """::: ask: exactly one box with at least two items "id: label"."""
    if len(block.boxes) != 1 or len(block.boxes[0].items) < 2:
        fail("'::: ask' braucht genau einen Kasten mit mindestens zwei Antworten")
    for item in block.boxes[0].items:
        m = _OPTION.match(item)
        if not m:
            fail("Antwort muss 'id: Beschriftung' sein: %r" % item)
        block.options.append(m.groups())


def parse_box_line(block, line, fail):
    if not line or line == "---":
        return
    m = _BOX.match(line)
    if m:
        title, ref = m.groups()
        block.boxes.append(Box(title, [], False, ref))
        return
    if not block.boxes:
        fail("Eintrag vor der ersten '##'-Überschrift")
    box = block.boxes[-1]
    if line.startswith("> "):
        box.notes.append(line[2:].strip())
        return
    if box.notes:
        fail("Hinweise ('> ') stehen unter den Einträgen, nicht dazwischen")
    num = _NUMBERED.match(line)
    if num:
        item, numbered = num.group(1), True
    elif line.startswith("- "):
        item, numbered = line[2:], False
    else:
        fail("Eintrag muss mit '- ' oder '1. ' beginnen (oder fehlt '---' vor dem Text?)")
    if box.items and box.numbered != numbered:
        fail("'- ' und '1. ' im selben Kasten gemischt")
    box.items.append(item.strip())
    box.numbered = numbered


def resolve_boxes(chapters, step_item, step_chapters=None):
    """Fills in reused boxes ({#id} without items) and the step list (titles of the
    chapters in step_chapters; if not given, of all chapters)."""
    titles = [ch.title for ch in chapters
              if ch.title and (step_chapters is None or ch.name in step_chapters)]
    known = {STEPS_ID: Box("", [step_item.format(title=t) for t in titles], True)}
    for ch in chapters:
        for block in ch.blocks:
            for box in block.boxes:
                if box.ref is None:
                    continue
                if box.items:
                    if box.ref in known:
                        raise ContentError("Kasten {#%s} doppelt definiert" % box.ref)
                    known[box.ref] = box
                elif box.ref in known:
                    box.items = known[box.ref].items
                    box.numbered = known[box.ref].numbered
                    box.title = box.title or known[box.ref].title
                else:
                    raise ContentError("Kasten {#%s} wird verwendet, bevor er definiert ist"
                                       % box.ref)
            if any(not box.title for box in block.boxes):
                raise ContentError("Kasten ohne Titel")
    return chapters
