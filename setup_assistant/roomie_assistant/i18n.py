"""Sprachdateien: Kapiteltexte (locales/<sprache>/*.md) und Oberflaechentexte (ui.toml).

Fehlt einer Sprache ein Text oder ein ganzes Kapitel, wird das deutsche Original verwendet.
"""

import tomllib
from pathlib import Path

from . import content

LOCALES_DIR = Path(__file__).resolve().parent / "locales"
DEFAULT_LANG = "de"


def available():
    return sorted(p.name for p in LOCALES_DIR.iterdir() if (p / "ui.toml").is_file())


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
            chapters.append(content.parse_chapter(path.read_text(encoding="utf-8"),
                                                  "%s/%s" % (path.parent.name, name)))
        self.chapters = content.resolve_boxes(chapters, self.texts["chapter.steplist_item"])
        self.step_titles = [ch.title for ch in self.chapters if ch.title]

    def ui(self, key, **values):
        return self.texts[key].format(**values)
