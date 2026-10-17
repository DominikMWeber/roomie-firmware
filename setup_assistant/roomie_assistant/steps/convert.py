"""Konvertierung der Klangdateien (Prototyp: nur Dateisuche)."""

from .. import APP_DIR

AUDIO_EXTENSIONS = {".mp3", ".wav", ".flac", ".ogg", ".aac", ".m4a"}
DEMO_FILES = ["klingel.mp3", "rufton.wav", "hallo.ogg", "nope.flac", "stups.m4a"]


def find_sound_files():
    found = sorted(p.name for p in APP_DIR.iterdir()
                   if p.is_file() and p.suffix.lower() in AUDIO_EXTENSIONS)
    if len(found) == 5:
        return found, False
    return DEMO_FILES, True
