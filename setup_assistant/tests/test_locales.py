"""Pruefungen fuer alle Sprachen in roomie_assistant/locales/ (vor allem fuer Uebersetzungen)."""

import string

import pytest

from roomie_assistant import i18n
from roomie_assistant.content import FLOWS, WELCOME
from roomie_assistant.flow import build_script, menu_width
from roomie_assistant.i18n import DEFAULT_LANG, Locale
from roomie_assistant.ui.assistant import Assistant
from roomie_assistant.ui.canvas import parse_markup, wrap_tokens
from roomie_assistant.ui.layout import H, STAGE_H, STAGE_TOP, TEXT_LINES, TEXT_W, W
from roomie_assistant.ui.theme import MONO_THEME

LANGS = i18n.available()
# Glyphen aus CP437, die Pythons cp437-Codec nicht abbildet (dort Steuerzeichen 0x10, 0x11, 0x1F,
# 0x18, 0x19)
PLACEHOLDERS = {"05_flash"}         # Kapitel ohne Aufgabe, bis ihr Inhalt fertig ist (Phase 5)
EXTRA_GLYPHS = "►◄▼↑↓"


def placeholders(text):
    return {name for _, name, _, _ in string.Formatter().parse(text) if name}


def structure(locale):
    return [[(b.stage, b.action, b.when, b.end, b.finished, b.only,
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
    # Schrittliste der Begruessung: jeder Eintrag in einer Zeile (Kasten W-4, Rand 4, "1. ")
    steps = next(box for ch in locale.chapters for b in ch.blocks for box in b.boxes
                 if box.ref == "steps")
    for item in steps.items:
        assert len(wrap_tokens(parse_markup(item), W - 4 - 4 - 3)) == 1, item
    for key in ("hint.nav", "hint.confirm", "hint.choose"):
        assert len(locale.ui(key) + "  " + locale.ui("hint.quit")) <= W - 2, key


@pytest.mark.parametrize("flow", [None, *FLOWS])           # None: Begrüßung
@pytest.mark.parametrize("lang", LANGS)
def test_every_page_fits_its_stage(lang, flow):
    locale = Locale(lang)
    assistant = Assistant(None, MONO_THEME, 0, False, locale)
    for entry in build_script(locale, flow):
        if entry["kind"] != "page":
            continue
        assistant.step, assistant.finished = entry["step"], entry["finished"]
        assistant.total = entry["total"]
        assistant.hint = locale.ui("hint.nav")          # wie in Assistant.show()
        assistant.stage, assistant.page = entry["stage"], entry["lines"]
        assistant.reveal = sum(len(line) for line in entry["lines"])
        chars = assistant.compose().chars
        below_stage = "".join(chars[STAGE_TOP + STAGE_H])
        assert not below_stage.strip(), "Bühne läuft über: %r" % entry["lines"]
        nav_hint_shown = "".join(chars[H]).startswith(" " + locale.ui("hint.nav"))
        assert nav_hint_shown, "ENTER/RÜCKTASTE fehlen in der Hinweiszeile"


@pytest.mark.parametrize("lang", LANGS)
def test_script_builds(lang):
    entries = build_script(Locale(lang))
    assert entries[-1]["end"] and entries[-1]["finished"]
    assert any(e["kind"] == "convert" for e in entries)


@pytest.mark.parametrize("lang", LANGS)
def test_start_menu_only_ends_the_welcome(lang):
    # Assistant.run() zeigt beim Zurueckkehren ins Startmenue die letzte Seite der Begruessung
    locale = Locale(lang)
    welcome = build_script(locale, None)
    assert [e["choose"] for e in welcome] == [False] * (len(welcome) - 1) + [True]
    assert all(e["step"] == 0 for e in welcome)
    for flow in FLOWS:
        assert not any(e.get("choose") for e in build_script(locale, flow)), flow


@pytest.mark.parametrize("lang", LANGS)
def test_steps_are_numbered_per_flow(lang):
    locale = Locale(lang)
    for flow, chapters in FLOWS.items():
        entries = build_script(locale, flow)
        cards = [e["stage"] for e in entries if e["kind"] == "page" and e["stage"][0] == "card"]
        titled = [ch for ch in locale.flow_chapters(flow) if ch.title]
        assert [c[1] for c in cards] == list(range(1, len(titled) + 1)), flow
        assert [c[2] for c in cards] == [ch.title for ch in titled], flow
        assert {e["total"] for e in entries} == {len(titled)}, flow
        last = entries[-1]
        assert last["end"], "%s endet nicht" % flow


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
def test_every_chapter_has_one_task_ending_with_the_done_prompt(lang):
    # Regel: Was der Nutzer tun muss, steht in einem Aufgaben-Kasten (::: task). Die Textseite
    # dazu endet in einer eigenen Zeile ("\" im .md) mit der Aufforderung, ERLEDIGT zu waehlen
    # ("Wenn Du ... hast, wähle ERLEDIGT."); davor fordert sie ausdruecklich dazu auf, die
    # Aufgabe/Schritte unten zu erledigen ("Jetzt bist Du dran: ..."), alles auf einer Seite
    # neben dem ERLEDIGT-Kasten.
    # ENTER-Aufforderungen gibt es in den Texten nicht: Weiter zeigt das blinkende ▼,
    # Aufgaben bestaetigt die Auswahl. Ausnahme: die Begruessung erklaert die Tasten.
    locale = Locale(lang)
    confirm_w = TEXT_W - menu_width(locale) - 1
    for chapter in locale.chapters:
        if chapter.name == WELCOME:
            continue
        for block in chapter.blocks:
            assert not any("ENTER" in text for text in block.texts), block.texts
    welcome, = locale.flow_chapters(None)
    assert not [b for b in welcome.blocks if b.stage == "task"], "Aufgaben gehören in die Abläufe"
    for flow in FLOWS:
        for chapter in locale.flow_chapters(flow):
            # mit ::: ask: genau eine Aufgabe je Antwort
            answers = [key for b in chapter.blocks for key, _ in b.options] or [None]
            for answer in answers:
                tasks = [b for b in chapter.blocks
                         if b.stage == "task" and (not b.only or flow in b.only)
                         and b.when in (None, answer)]
                if chapter.name in PLACEHOLDERS:
                    assert not tasks, (flow, chapter.name)
                    continue
                assert len(tasks) == 1, (flow, chapter.name, answer)
                check_task_text(tasks[0].texts[-1], confirm_w, locale.ui("choice.done"))


def check_task_text(last, confirm_w, done):
    *instruction, prompt = last.split("\n")
    assert prompt.endswith(done + "."), last
    assert instruction and done not in instruction[-1], "Aufforderung fehlt: %r" % last
    assert len(wrap_tokens(parse_markup(last), confirm_w)) <= TEXT_LINES, last


@pytest.mark.parametrize("lang", LANGS)
def test_confirm_pages_keep_text_clear_of_the_menu(lang):
    locale = Locale(lang)
    entries = [e for e in build_script(locale) if e["kind"] == "page"]
    confirm = [e for e in entries if e["confirm"]]
    tasks = [b for ch in locale.flow_chapters("full") for b in ch.blocks if b.stage == "task"]
    assert len(confirm) == len(tasks)
    assistant = Assistant(None, MONO_THEME, 0, False, locale)
    for entry in confirm:
        assistant.stage, assistant.page = entry["stage"], entry["lines"]
        assistant.reveal = sum(len(line) for line in entry["lines"])
        assistant.menu = False
        plain_rows = ["".join(r) for r in assistant.compose().chars[1:5]]
        assistant.menu = True
        menu_rows = ["".join(r) for r in assistant.compose().chars[1:5]]
        for before, after in zip(plain_rows, menu_rows):
            text = before[2:W - 2].rstrip()
            assert after.startswith(before[:2 + len(text)]), "Menü überdeckt Text: %r" % text


class FakeKeyboard:
    def __init__(self, keys):
        self.keys = list(keys)

    def poll(self):
        return self.keys.pop(0) if self.keys else None

    def flush(self):
        pass


@pytest.mark.parametrize("keys, expected", [
    (["enter"], "enter"),                               # ERLEDIGT
    (["back"], "back"),                                 # RÜCKTASTE: eine Seite zurück
    ([None, "key", "enter"], "enter"),                  # andere Tasten ignorieren
])
def test_wait_confirm(monkeypatch, keys, expected):
    assistant = Assistant(FakeKeyboard(keys), MONO_THEME, 0, False, Locale(DEFAULT_LANG))
    monkeypatch.setattr(assistant, "draw", lambda compose=None: None)
    assert assistant.wait_confirm() == expected
    assert not assistant.menu and assistant.hint == assistant.t("hint.nav")



def test_title_screen_fits():
    assistant = Assistant(None, MONO_THEME, 0, False, Locale(DEFAULT_LANG))
    chars = ["".join(row) for row in assistant.compose_title().chars]
    mascot_rows = [r for r in range(len(chars)) if "▀" in chars[r] or "█" in chars[r]]
    assert max(mascot_rows) < H - 1, "Maskottchen überdeckt 'DRÜCKE ENTER'"


@pytest.mark.parametrize("keys, expected_flow, result", [
    (["enter"], "full", "enter"),                       # erster Eintrag vorausgewählt
    (["down", "enter"], "flash", "enter"),
    (["down", "down", "enter"], "convert", "enter"),
    (["up", "enter"], "convert", "enter"),              # ↑ springt vom ersten zum letzten
    (["down", "back"], "full", "back"),                 # RÜCKTASTE: zurück, Ablauf bleibt
])
def test_wait_menu(monkeypatch, keys, expected_flow, result):
    assistant = Assistant(FakeKeyboard(keys), MONO_THEME, 0, False, Locale(DEFAULT_LANG))
    monkeypatch.setattr(assistant, "draw", lambda compose=None: None)
    assert assistant.wait_menu() == result
    assert assistant.flow == expected_flow


@pytest.mark.parametrize("keys, answer, result", [
    (["enter"], "nopro", "enter"),                      # erste Antwort vorausgewählt
    (["down", "enter"], "pro", "enter"),
    (["down", "back"], None, "back"),                   # RÜCKTASTE: keine Antwort
])
def test_wait_ask(monkeypatch, keys, answer, result):
    assistant = Assistant(FakeKeyboard(keys), MONO_THEME, 0, False, Locale(DEFAULT_LANG))
    monkeypatch.setattr(assistant, "draw", lambda compose=None: None)
    assistant.conv_result = "ok"
    assert assistant.wait_ask(("nopro", "pro")) == result
    assert assistant.answers.get(("nopro", "pro")) == answer
    assert assistant.conv_result == (None if answer else "ok")  # neue Antwort: neu konvertieren


@pytest.mark.parametrize("flow", ["full", "convert"])
@pytest.mark.parametrize("answer", ["nopro", "pro"])
def test_pro_skips_the_conversion(monkeypatch, flow, answer):
    # Ablauf ab der Frage in Schritt 3 mit ENTER durchspielen
    locale = Locale(DEFAULT_LANG)
    assistant = Assistant(None, MONO_THEME, 0, False, locale)
    script = build_script(locale, flow)
    ask = next(i for i, e in enumerate(script) if e.get("ask"))
    shown, converted = [], []

    def show(entry, forward):
        shown.append(entry)
        if entry["ask"]:
            assistant.answers[entry["ask"]] = answer
        return "enter"

    monkeypatch.setattr(assistant, "show", show)
    monkeypatch.setattr(assistant, "convert_sounds", lambda: converted.append(1) or "ok")
    assert assistant.play(script, ask) == "done"
    assert bool(converted) == (answer == "nopro")
    confirm = [e for e in shown if e["confirm"] and e["step"] == shown[0]["step"]]
    assert len(confirm) == 1                            # genau eine Aufgabe in Schritt 3
    if flow == "convert":
        assert shown[-1]["end"] and shown[-1]["finished"]



@pytest.mark.parametrize("flow", ["full", "convert"])
def test_partial_conversion_warns_and_backspace_returns_to_the_task(monkeypatch, flow):
    locale = Locale(DEFAULT_LANG)
    assistant = Assistant(None, MONO_THEME, 0, False, locale)
    script = build_script(locale, flow)
    ask = next(i for i, e in enumerate(script) if e.get("ask"))
    shown, keys = [], iter(["enter"] * 3 + ["back"] + ["enter"] * 40)

    def show(entry, forward):
        shown.append(entry)
        if entry["ask"]:
            assistant.answers[entry["ask"]] = "nopro"
        return next(keys)

    monkeypatch.setattr(assistant, "show", show)
    monkeypatch.setattr(assistant, "convert_sounds", lambda: "partial")
    assert assistant.play(script, ask) == "done"
    # Frage, Dateinamen, Aufgabe, Warnung, RÜCKTASTE -> Aufgabe, ERLEDIGT -> neu umwandeln
    # -> Warnung
    assert [e["when"] for e in shown[:6]] == [None, "nopro", "nopro", "partial", "nopro", "partial"]
    assert shown[4]["confirm"]
    if flow == "convert":
        assert shown[-1]["when"] == "partial" and shown[-1]["end"]
