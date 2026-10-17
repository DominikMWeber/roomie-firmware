"""Layout (Bildschirm in Zeichen): zwei feste Groessen, beim Start gewaehlt."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Layout:
    name: str
    w: int                  # Bildschirmbreite
    h: int                  # Bildschirmhoehe (ohne Hinweiszeile darunter)
    sprite: str             # Maskottchen-Groesse (Schluessel in sprites.SPRITES)
    box_top: int = 0        # Gespraechsbalken am oberen Rand
    box_h: int = 6
    stage_top: int = 7      # Buehne: Maskottchen, Infokasten, Titelkarte, Konvertierung

    @property
    def stage_h(self):
        return self.h - self.stage_top - 1

    @property
    def text_w(self):       # Textbreite im Gespraechsbalken
        return self.w - 4

    @property
    def text_lines(self):
        return self.box_h - 2


# klein: passt in ein 80x24-Terminal (Linux/macOS-Standard)
SMALL = Layout("small", 64, 23, "small")
# gross: passt in das Windows-Konsolenfenster (Standard 120x30)
LARGE = Layout("large", 100, 29, "large")
LAYOUTS = {"small": SMALL, "large": LARGE}


def choose(columns, lines):
    """Die groesste Groesse, die ins Terminal passt (sonst die kleine)."""
    for layout in (LARGE, SMALL):
        if columns >= layout.w and lines >= layout.h + 1:
            return layout
    return SMALL
