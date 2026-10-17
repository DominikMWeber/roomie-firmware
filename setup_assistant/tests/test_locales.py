"""Pruefungen fuer alle Sprachen in roomie_assistant/locales/ (vor allem fuer Uebersetzungen)."""

import string

import pytest

from roomie_assistant import i18n
from roomie_assistant.flow import build_script
from roomie_assistant.i18n import DEFAULT_LANG, Locale
from roomie_assistant.ui.layout import W

LANGS = i18n.available()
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
    locale = Locale(lang)
    for title in locale.step_titles:
        assert len(title) <= W - 6, title
    hint = locale.ui("hint.nav") + "  " + locale.ui("hint.quit")
    assert len(hint) <= W - 2


@pytest.mark.parametrize("lang", LANGS)
def test_script_builds(lang):
    entries = build_script(Locale(lang))
    assert entries[-1]["end"] and entries[-1]["finished"]
    assert any(e["kind"] == "convert" for e in entries)
