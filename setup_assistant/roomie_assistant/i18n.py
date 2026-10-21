"""Sprachdateien: Kapiteltexte (locales/<sprache>/*.md) und Oberflaechentexte (ui.toml).

Fehlt einer Sprache ein Text oder ein ganzes Kapitel, wird das deutsche Original verwendet.
"""

import locale as _locale
import os
import tomllib
from pathlib import Path

from . import content

LOCALES_DIR = Path(__file__).resolve().parent / "locales"
DEFAULT_LANG = "de"         # Originaltexte; Rueckfall fuer fehlende Uebersetzungen
FOREIGN_LANG = "en"         # fuer Systemsprachen, fuer die es keine Uebersetzung gibt


def available():
    return sorted(p.name for p in LOCALES_DIR.iterdir() if (p / "ui.toml").is_file())


def system_languages():
    """Sprachcodes des Systems ("de", "en", ...), wichtigste zuerst."""
    codes = []
    if os.name == "nt":
        import ctypes
        langid = ctypes.windll.kernel32.GetUserDefaultUILanguage()    # Anzeigesprache
        codes.append(_locale.windows_locale.get(langid, ""))
    for var in ("LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"):
        codes.extend(os.environ.get(var, "").split(":"))            # LANGUAGE: "de:en"
    return [c[:2].lower() for c in codes if c[:2].isalpha() and c not in ("C", "POSIX")]


def choose(requested=None):
    """--lang, sonst Systemsprache, sonst Englisch."""
    langs = available()
    if requested in langs:
        return requested
    return next((c for c in system_languages() if c in langs), FOREIGN_LANG)


def load_ui(lang):
    """ui.toml als flaches Dict mit Schluesseln wie "hint.nav"."""
    with open(LOCALES_DIR / lang / "ui.toml", "rb") as f:
        data = tomllib.load(f)
    flat = {}

    def walk(prefix, table):
        for key, value in table.items():
            if isinstance(value, dict):
                walk(prefix + key + ".", value)
            else:
                flat[prefix + key] = value

    walk("", data)
    return flat


def chapter_files(lang):
    return sorted(p.name for p in (LOCALES_DIR / lang).glob("*.md"))


class Locale:
    def __init__(self, lang=DEFAULT_LANG):
        self.lang = lang
        self.texts = load_ui(DEFAULT_LANG)
        if lang != DEFAULT_LANG:
            self.texts.update(load_ui(lang))
        chapters = []
        for name in chapter_files(DEFAULT_LANG):
            path = LOCALES_DIR / lang / name
            if not path.is_file():
                path = LOCALES_DIR / DEFAULT_LANG / name
            chapter = content.parse_chapter(path.read_text(encoding="utf-8"),
                                            "%s/%s" % (path.parent.name, name))
            chapter.name = Path(name).stem
            chapters.append(chapter)
        self.chapters = content.resolve_boxes(chapters, self.texts["chapter.steplist_item"],
                                              content.FLOWS["full"])
        # Schritte des kompletten Ablaufs (--chapter, Schrittliste der Begruessung)
        self.step_titles = [ch.title for ch in self.chapters
                            if ch.title and ch.name in content.FLOWS["full"]]

    def flow_chapters(self, flow):
        """Kapitel eines Ablaufs; flow=None: die Begruessung (content.WELCOME)."""
        names = content.FLOWS[flow] if flow else (content.WELCOME,)
        by_name = {ch.name: ch for ch in self.chapters}
        return [by_name[name] for name in names]

    def ui(self, key, **values):
        return self.texts[key].format(**values)
