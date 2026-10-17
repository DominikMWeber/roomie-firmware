"""Pruefungen fuer alle Sprachen in roomie_assistant/locales/ (vor allem fuer Uebersetzungen)."""

import string

import pytest

from roomie_assistant import i18n
from roomie_assistant.flow import build_script
from roomie_assistant.i18n import DEFAULT_LANG, Locale
from roomie_assistant.ui.assistant import Assistant
from roomie_assistant.ui.canvas import parse_markup, wrap_tokens
from roomie_assistant.ui.layout import LAYOUTS, SMALL
from roomie_assistant.ui.theme import MONO_THEME

LANGS = i18n.available()
SIZES = sorted(LAYOUTS)
# Glyphen aus CP437, die Pythons cp437-Codec nicht abbildet (dort Steuerzeichen 0x10, 0x11, 0x1F)
EXTRA_GLYPHS = "►◄▼"


def placeholders(text):
    return {name for _, name, _, _ in string.Formatter().parse(text) if name}


def structure(locale):
    return [[(b.stage, b.action, b.when, b.end, b.finished,
              [(len(box.items), box.numbered) for box in b.boxes])
             for b in ch.blocks] for ch in locale.chapters]


def all_texts(locale):
    yield from locale.texts.values()
    for ch in locale.chapters:
        yield ch.title or ""
        for block in ch.blocks:
            yield from block.texts
            for box in block.boxes:
                yield box.title
                yield from box.items


def test_default_language_exists():
    assert DEFAULT_LANG in LANGS


@pytest.mark.parametrize("lang", LANGS)
def test_ui_keys_and_placeholders_match_default(lang):
    default, own = i18n.load_ui(DEFAULT_LANG), i18n.load_ui(lang)
    assert set(own) <= set(default), "unbekannte Schlüssel"
    for key, text in own.items():
        assert placeholders(text) == placeholders(default[key]), key


@pytest.mark.parametrize("lang", LANGS)
def test_chapters_match_default_structure(lang):
    assert set(i18n.chapter_files(lang)) <= set(i18n.chapter_files(DEFAULT_LANG))
    assert structure(Locale(lang)) == structure(Locale(DEFAULT_LANG))


@pytest.mark.parametrize("lang", LANGS)
def test_texts_only_use_console_glyphs(lang):
    # Windows-Konsole (Consolas) / CP437: kein Emoji, kein "…", keine typografischen Anfuehrungszeichen
    for text in all_texts(Locale(lang)):
        bad = {ch for ch in text if ch not in EXTRA_GLYPHS and not ch.encode("cp437", "ignore")}
        assert not bad, "%r in %r" % ("".join(sorted(bad)), text)


@pytest.mark.parametrize("lang", LANGS)
def test_titles_fit_on_screen(lang):
    # gegen die kleine Groesse geprueft, die grosse hat mehr Platz
    W = SMALL.w
    locale = Locale(lang)
    for title in locale.step_titles:
        assert len(title) <= W - 6, title
    # Schrittliste der Begruessung: jeder Eintrag in einer Zeile (Kasten W-4, Rand 4, "1. ")
    steps = next(box for ch in locale.chapters for b in ch.blocks for box in b.boxes
                 if box.ref == "steps")
    for item in steps.items:
        assert len(wrap_tokens(parse_markup(item), W - 4 - 4 - 3)) == 1, item
    hint = locale.ui("hint.nav") + "  " + locale.ui("hint.quit")
    assert len(hint) <= W - 2


@pytest.mark.parametrize("size", SIZES)
@pytest.mark.parametrize("lang", LANGS)
def test_every_page_fits_its_stage(lang, size):
    locale, layout = Locale(lang), LAYOUTS[size]
    assistant = Assistant(None, MONO_THEME, 0, False, locale, layout)
    for entry in build_script(locale, layout):
        if entry["kind"] != "page":
            continue
        assistant.step, assistant.finished = entry["step"], entry["finished"]
        assistant.hint = assistant.nav_hint()           # wie in Assistant.show()
        assistant.stage, assistant.page = entry["stage"], entry["lines"]
        assistant.reveal = sum(len(line) for line in entry["lines"])
        chars = assistant.compose().chars
        below_stage = "".join(chars[layout.stage_top + layout.stage_h])
        assert not below_stage.strip(), "Bühne läuft über: %r" % entry["lines"]
        nav_hint_shown = "".join(chars[layout.h]).startswith(" " + locale.ui("hint.nav"))
        assert nav_hint_shown == (entry["step"] == 0), "ENTER/RÜCKTASTE nur in der Begrüßung"


@pytest.mark.parametrize("size", SIZES)
@pytest.mark.parametrize("lang", LANGS)
def test_script_builds(lang, size):
    entries = build_script(Locale(lang), LAYOUTS[size])
    assert entries[-1]["end"] and entries[-1]["finished"]
    assert any(e["kind"] == "convert" for e in entries)


@pytest.mark.parametrize("env, requested, expected", [
    ({"LANG": "de_DE.UTF-8"}, None, "de"),
    ({"LANG": "en_GB.UTF-8"}, None, "en"),
    ({"LANG": "fr_FR.UTF-8"}, None, "en"),          # keine Uebersetzung: Englisch
    ({"LANG": "C.UTF-8"}, None, "en"),
    ({"LANGUAGE": "fr:de", "LANG": "en_US"}, None, "de"),
    ({"LC_ALL": "de_AT.UTF-8", "LANG": "en_US"}, None, "de"),
    ({"LANG": "de_DE.UTF-8"}, "en", "en"),          # --lang gewinnt
    ({"LANG": "de_DE.UTF-8"}, "xx", "de"),          # unbekanntes --lang: wie ohne
])
def test_choose_language(monkeypatch, env, requested, expected):
    if i18n.os.name == "nt":
        pytest.skip("Windows nutzt die Anzeigesprache statt der Umgebungsvariablen")
    for var in ("LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"):
        monkeypatch.delenv(var, raising=False)
    for var, value in env.items():
        monkeypatch.setenv(var, value)
    assert i18n.choose(requested) == expected


@pytest.mark.parametrize("lang", LANGS)
def test_every_chapter_has_one_task_ending_with_enter(lang):
    # Regel: Was der Nutzer tun muss, steht in einem Aufgaben-Kasten (::: task). Die Textseite
    # dazu endet mit einem passenden "Drücke ENTER, sobald ..." in einer eigenen Zeile ("\" im
    # .md), das mit dem Text davor auf dieselbe Seite passt. Info-Kaesten fordern nie dazu auf.
    for chapter in Locale(lang).chapters:
        tasks = [b for b in chapter.blocks if b.stage == "task"]
        assert len(tasks) == 1, chapter.title or "Begrüßung"
        last = tasks[0].texts[-1]
        assert "ENTER" in last.split("\n")[-1], last
        for layout in LAYOUTS.values():
            assert len(wrap_tokens(parse_markup(last), layout.text_w)) <= layout.text_lines, last
        for block in chapter.blocks:
            if block.stage == "lists":
                assert not any("ENTER" in text for text in block.texts), block.texts


@pytest.mark.parametrize("size", SIZES)
def test_title_screen_fits(size):
    layout = LAYOUTS[size]
    assistant = Assistant(None, MONO_THEME, 0, False, Locale(DEFAULT_LANG), layout)
    assistant.t0 = 0.0                                  # "DRÜCKE ENTER" sichtbar
    chars = ["".join(row) for row in assistant.compose_title().chars]
    mascot_rows = [r for r in range(len(chars)) if "▀" in chars[r] or "█" in chars[r]]
    assert max(mascot_rows) < layout.h - 1, "Maskottchen überdeckt 'DRÜCKE ENTER'"


def test_layout_choice():
    from roomie_assistant.ui.layout import LARGE, choose
    assert choose(120, 30) is LARGE
    assert choose(80, 24) is SMALL
    assert choose(99, 40) is SMALL
    assert choose(60, 20) is SMALL                      # zu klein: Hinweis kommt beim Zeichnen
