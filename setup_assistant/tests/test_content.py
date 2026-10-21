import pytest

from roomie_assistant.content import ContentError, parse_chapter, resolve_boxes

SAMPLE = """\
<!-- Kommentar
     ueber zwei Zeilen -->
# Titel

::: mascot
Erste Zeile
geht hier weiter.

Zweiter Text.
:::

::: lists
## KASTEN {#k}
1. eins
2. zwei

## ANDERS
- a
---
Text.
:::

::: run convert
:::

::: convert when=fail end
Schade.\\
Drücke ENTER.
:::

::: lists finished
## {#k}
---
Nochmal.
:::
"""


def test_parse_sample():
    ch = parse_chapter(SAMPLE)
    assert ch.title == "Titel"
    mascot, lists, run, conv, again = ch.blocks
    assert mascot.stage == "mascot"
    assert mascot.texts == ["Erste Zeile geht hier weiter.", "Zweiter Text."]
    assert [(b.title, b.items, b.numbered) for b in lists.boxes] == [
        ("KASTEN", ["eins", "zwei"], True), ("ANDERS", ["a"], False)]
    assert lists.texts == ["Text."]
    assert (run.stage, run.action, run.texts) == ("run", "convert", [])
    assert (conv.when, conv.end, conv.finished) == ("fail", True, False)
    assert conv.texts == ["Schade.\nDrücke ENTER."]
    assert again.finished and again.boxes[0].ref == "k" and again.boxes[0].items == []


def test_resolve_reuses_boxes_and_builds_step_list():
    chapters = [parse_chapter("::: lists\n## SCHRITTE {#steps}\n---\nHallo.\n:::\n"),
                parse_chapter(SAMPLE)]
    resolve_boxes(chapters, "Schritt: {title}")
    assert chapters[0].blocks[0].boxes[0].items == ["Schritt: Titel"]
    reused = chapters[1].blocks[-1].boxes[0]
    assert (reused.title, reused.items, reused.numbered) == ("KASTEN", ["eins", "zwei"], True)


@pytest.mark.parametrize("text, line, message", [
    ("Hallo\n", 1, "außerhalb"),
    ("::: mascot\nText\n", 1, "fehlt am Ende"),
    ("::: bubble\nText\n:::\n", 1, "unbekannter Block"),
    ("::: mascot laut\nText\n:::\n", 1, "unbekannte Option"),
    ("::: mascot\n:::\n", 2, "ohne Text"),
    ("::: lists\n## K\n- a\nText\n:::\n", 4, "'- ' oder '1. '"),
    ("::: lists\n## K\n- a\n:::\n", 4, "'---' fehlt"),
    ("::: lists\n## K\n- a\n1. b\n---\nT\n:::\n", 4, "gemischt"),
    ("::: run\n:::\n", 1, "Aktion"),
])
def test_errors_name_file_and_line(text, line, message):
    with pytest.raises(ContentError, match=r"^x\.md:%d: .*%s" % (line, message)):
        parse_chapter(text, "x.md")


def test_task_block_parses_like_lists():
    block = parse_chapter("::: task\n## INFO\n- a\n## TUN\n- b\n---\nLos.\\\nENTER.\n:::\n").blocks[0]
    assert block.stage == "task"
    assert [box.title for box in block.boxes] == ["INFO", "TUN"]
    assert block.texts == ["Los.\nENTER."]


def test_box_notes_are_per_occurrence():
    chapters = [parse_chapter("::: lists\n## K {#k}\n- a\n> erst\n---\nT\n:::\n"
                              "::: task\n## {#k}\n> zwei\n---\nT\n:::\n")]
    resolve_boxes(chapters, "{title}")
    first, reused = (b.boxes[0] for b in chapters[0].blocks)
    assert (first.items, first.notes) == (["a"], ["erst"])
    assert (reused.items, reused.notes) == (["a"], ["zwei"])
    with pytest.raises(ContentError, match="unter den Einträgen"):
        parse_chapter("::: lists\n## K\n> n\n- a\n---\nT\n:::\n")


def test_unknown_box_reference():
    with pytest.raises(ContentError, match="bevor er definiert"):
        resolve_boxes([parse_chapter("::: lists\n## {#nope}\n---\nT\n:::\n")], "{title}")


def test_ask_options_become_conditions():
    ch = parse_chapter("""\
::: ask
## FRAGE?
- nopro: Nein
- pro: Ja
---
Text.
:::

::: run convert when=nopro
:::

::: mascot when=pro
Profi.
:::
""")
    ask, run, pro = ch.blocks
    assert ask.options == [("nopro", "Nein"), ("pro", "Ja")]
    assert run.when == "nopro" and pro.when == "pro"


@pytest.mark.parametrize("text, message", [
    ("::: mascot when=pro\nText.\n:::\n", "unbekannte Option 'when=pro'"),  # before the question
    ("::: ask\n## F\n- a: A\n---\nText.\n:::\n", "mindestens zwei Antworten"),
    ("::: ask\n## F\n- a: A\n- B\n---\nText.\n:::\n", "'id: Beschriftung'"),
])
def test_ask_errors(text, message):
    with pytest.raises(ContentError, match=message):
        parse_chapter(text)

