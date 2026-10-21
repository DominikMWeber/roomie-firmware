r"""Kapiteltexte einlesen (locales/<sprache>/NN_*.md, eine Datei pro Kapitel).

Format (kleine Markdown-Teilmenge):

    <!-- Kommentar, wird ignoriert -->
    # Kapiteltitel                 (fehlt in Kapitel 0 = Begruessung)

    ::: mascot                     ein Block = ein Gespraechsbalken-Abschnitt mit Buehne
    Erster Text. Zeilen eines Absatzes werden mit Leerzeichen verbunden.

    Zweiter Text, beginnt auf einer neuen Seite. Ein "\" am Zeilenende\
    erzwingt einen Zeilenumbruch auf derselben Seite.
    :::

    ::: lists                      Infokaesten auf der Buehne, Text nach "---"
    ## KASTENTITEL {#id}           {#id} optional: Kasten spaeter wiederverwenden
    1. nummerierter Eintrag        (oder "- Eintrag" fuer Aufzaehlung)
    > Hinweis                      Absatz ohne Aufzaehlung/Checkbox unter den Eintraegen
    ## {#id}                       wiederverwendeter Kasten (ohne Eintraege, Hinweise erlaubt)
    ---
    Text.
    :::

    ::: task                       wie lists, aber der letzte Kasten wird als Aufgabe
    ## KASTENTITEL                 gezeichnet (Doppelrahmen, "AUFGABE: "-Titel, Checkboxen),
    - Eintrag                      Kaesten darueber als Info; fuer alles, was der Nutzer tun
    ---                            muss. Die Seite endet mit "Wenn ..., waehle ERLEDIGT.",
    Jetzt bist Du dran: ...\       danach kommt der ERLEDIGT-Kasten zur Bestaetigung.
    Wenn Du ... hast, wähle ERLEDIGT.
    :::

    ::: choose                     Auswahlmenue der Ablaeufe (FLOWS) auf der Buehne; nur in WELCOME
    ::: ask                        Frage mit Auswahlmenue auf der Buehne (wie das Startmenue):
    ## MENUETITEL                  ein Kasten, Eintraege "- id: Beschriftung". Jede id ist danach
    - nopro: Ich bin kein Profi    im selben Kapitel eine Bedingung fuer when=, z. B.
    - pro: Ich bin ein Profi       "::: task when=pro" (nur nach dieser Antwort gezeigt;
    ---                            gilt auch fuer "::: run convert when=nopro").
    Text mit der Frage.
    ::: convert when=ok            Buehne der Konvertierung; when=ok|partial|fail
    ::: mascot finished end        finished = Abschlussbildschirm, end = ENTER beendet
    ::: run convert                fuehrt die Konvertierung aus (Block ohne Inhalt)
    ::: mascot only=full           Block nur in diesen Ablaeufen (Komma-Liste, siehe FLOWS)

Die Kasten-ID "steps" ist vordefiniert: die Titel der Kapitel des kompletten Ablaufs.
"""

import re
from dataclasses import dataclass, field

STAGES = ("mascot", "lists", "task", "choose", "ask", "convert", "run")
ACTIONS = ("convert",)
WHEN = ("ok", "partial", "fail")   # Ergebnis der Konvertierung; partial = Dateien fehlten
STEPS_ID = "steps"

# Begruessung mit dem Startmenue; gehoert zu keinem Ablauf
WELCOME = "00_welcome"
# Ablaeufe, in der Reihenfolge des Startmenues: Kapitel (Dateinamen ohne .md) je Ablauf.
# Kapitel ohne Titel (Einleitung) zaehlen nicht als Schritt.
FLOWS = {
    "full": ("00_intro_full", "01_sounds", "02_sd_card", "03_convert", "04_copy"),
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
    ref: str = None             # gesetzt: Eintraege kommen aus dem Kasten mit dieser ID
    notes: list = field(default_factory=list)   # "> Hinweis" unter den Eintraegen, je Vorkommen


@dataclass
class Block:
    stage: str
    boxes: list = field(default_factory=list)
    texts: list = field(default_factory=list)
    when: str = None
    end: bool = False
    finished: bool = False
    action: str = None
    only: tuple = ()            # leer: in allen Ablaeufen, sonst nur in diesen
    options: list = field(default_factory=list)     # ::: ask: [(id, Beschriftung), ...]


@dataclass
class Chapter:
    title: str
    blocks: list
    name: str = ""              # Dateiname ohne .md, z. B. "03_convert" (siehe FLOWS)


def parse_chapter(text, source="<text>"):
    lines = _COMMENT.sub(lambda m: "\n" * m.group().count("\n"), text).split("\n")
    title = None
    blocks = []
    block = None
    block_line = 0
    in_boxes = False
    para = []
    conditions = set(WHEN)      # erlaubte when=-Werte; ::: ask fuegt seine ids hinzu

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
    """::: ask: genau ein Kasten mit mindestens zwei Eintraegen "id: Beschriftung"."""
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
    """Fuellt wiederverwendete Kaesten ({#id} ohne Eintraege) und die Schrittliste
    (Titel der Kapitel in step_chapters, ohne Angabe: aller Kapitel)."""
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
