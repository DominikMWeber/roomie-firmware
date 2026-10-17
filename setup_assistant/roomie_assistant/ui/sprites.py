"""Pixelgrafik: Maskottchen und Schriftzug."""

from dataclasses import dataclass

# --------------------------------------------------------------------------
# Maskottchen als Pixel-Sprite (nach roomie-logo-small.png), zwei Groessen.
# Gezeichnet ist jeweils die linke Haelfte, die rechte entsteht durch Spiegeln.
# Je zwei Pixelzeilen ergeben eine Textzeile ("▀" mit Vorder-/Hintergrundfarbe).
# --------------------------------------------------------------------------


@dataclass(frozen=True)
class Sprite:
    left: tuple             # linke Haelfte, Zeilen gleich lang
    gloss_rows: tuple       # Glanzlicht ("l") nur links: rechts in diesen Zeilen zu "m"
    eyes: tuple             # (y0, y1, x0, x1) Augenbereich, beim Blinzeln uebermalt
    blink_line: tuple       # (y, x0, x1) geschlossenes Auge
    mouth: tuple            # (y0, y1, x0, x1) Mundbereich, beim Sprechen uebermalt
    mouth_closed: tuple     # ((y, x0, x1), ...) Linien des geschlossenen Mundes

    @property
    def width(self):
        return 2 * len(self.left[0])

    @property
    def rows(self):         # Hoehe in Textzeilen
        return len(self.left) // 2


# 30x28 Pixel (14 Textzeilen)
SMALL_SPRITE = Sprite(
    left=(
        ".....XX........",
        ".....XlXX......",
        ".....XllmX.....",
        ".....XlllmX....",
        ".....XmllmX....",
        "......XmlmmXXXX",
        ".......XmmXllmm",
        "........XXlmmmm",
        ".......Xdmmmmmm",
        "......Xdmmmmmmm",
        "......XdmXXXXmm",
        "......XdXwwwwXm",
        ".....XdmXwXXwXm",
        ".....XdmXwXXwXm",
        ".....XdmXwwwwXm",
        ".....XdmmXXXXmm",
        ".....Xdmmmmmmmm",
        "....XXdmmXXXXXX",
        "...XlXdmmXlllll",
        "..XlmXdmmmXyyyy",
        ".XmmmXdmmmmXXXX",
        "XmmmdXdmmmmmmmm",
        "XmdXXXdllmmmmmm",
        ".XXX.Xdmlllmmmm",
        ".....Xdmmllllll",
        ".....Xddmmmllll",
        "......XddmmmmmX",
        ".......XXXXXXX.",
    ),
    gloss_rows=(6, 7),
    eyes=(10, 16, 8, 14),
    blink_line=(13, 9, 13),
    mouth=(17, 21, 9, 15),
    mouth_closed=((18, 9, 10), (19, 10, 11), (20, 11, 15)),
)

# 40x40 Pixel (20 Textzeilen), fuer die grosse Bildschirmgroesse
LARGE_SPRITE = Sprite(
    left=(
        ".....XX.............",
        ".....XlXX...........",
        ".....XlllX..........",
        ".....XllllX.........",
        ".....XlllllX........",
        ".....XmllllX........",
        "......XmlllmX.......",
        ".......XmllmX.......",
        "........XmlmXXXXXXXX",
        ".........XmmXllllmmm",
        "..........XXdllmmmmm",
        "..........Xdmmmmmmmm",
        ".........XdmmXXXXmmm",
        ".........XdmXwwwwXmm",
        "........XdmXwXXXXwXm",
        "........XdmXwXwXXwXm",
        ".......XdmmXwXXXXwXm",
        ".......XdmmXwXXXXwXm",
        ".......XdmmmXwwwwXmm",
        ".......XdmmmmXXXXmmm",
        ".......Xdmmmmmmmmmmm",
        ".......XdmmmmXXXXXXX",
        "......XXdmmmmXllllll",
        ".....XlXdmmmmXllllll",
        "....XllXdmmmmmXyyyyy",
        "...XlmmXdmmmmmmXyyyy",
        "..XlmmmXdmmmmmmmXXXX",
        ".XmmmmmXdmmmmmmmmmmm",
        "XmmmmmdXdmmmmmmmllll",
        "XmmmddXXdmmmmmllllll",
        "XmdXXX.Xdmmmmlllllll",
        ".XX....Xdmmmmlllllll",
        ".......Xddmmmmllllll",
        ".......Xddmmmmmlllll",
        ".......Xdddmmmmmmlll",
        ".......XXddmmmmmmmmm",
        "........XddmmmmmmXXX",
        ".........XddmmmmX...",
        ".........XXddmmXX...",
        "...........XXXX.....",
    ),
    gloss_rows=(9, 10),
    eyes=(12, 20, 11, 19),
    blink_line=(16, 12, 18),
    mouth=(21, 27, 13, 20),
    mouth_closed=((22, 13, 14), (23, 14, 15), (24, 15, 20)),
)

SPRITES = {"small": SMALL_SPRITE, "large": LARGE_SPRITE}


def sprite_pixels(sprite, blink, mouth_closed):
    w = sprite.width
    rows = [list(r + r[::-1]) for r in sprite.left]
    for y in sprite.gloss_rows:             # Glanzlicht nur oben links
        rows[y][w // 2:] = ["m" if c == "l" else c for c in rows[y][w // 2:]]

    def mirrored(y, x, color):
        rows[y][x] = color
        rows[y][w - 1 - x] = color

    def fill(y0, y1, x0, x1, color):
        for y in range(y0, y1):
            for x in range(x0, x1):
                mirrored(y, x, color)

    if blink:
        fill(*sprite.eyes, "m")
        y, x0, x1 = sprite.blink_line
        fill(y, y + 1, x0, x1, "X")
    if mouth_closed:
        fill(*sprite.mouth, "m")
        for y, x0, x1 in sprite.mouth_closed:
            fill(y, y + 1, x0, x1, "X")
    return rows


# Schriftzug "roomie" als Pixel-Font (10 Pixel hoch = 5 Textzeilen)
GLYPHS = {
    "r": ["......", "......", "......", "XX.XXX", "XXXX..", "XX....",
          "XX....", "XX....", "XX....", "......"],
    "o": ["......", "......", "......", ".XXXX.", "XX..XX", "XX..XX",
          "XX..XX", "XX..XX", ".XXXX.", "......"],
    "m": ["..........", "..........", "..........", "XXXXXXXXX.", "XX..XX..XX",
          "XX..XX..XX", "XX..XX..XX", "XX..XX..XX", "XX..XX..XX", ".........."],
    "i": ["XX", "XX", "..", "XX", "XX", "XX", "XX", "XX", "XX", ".."],
    "e": ["......", "......", "......", ".XXXX.", "XX..XX", "XXXXXX",
          "XX....", "XX..XX", ".XXXX.", "......"],
}


def wordmark_pixels(text="roomie"):
    rows = ["".join(GLYPHS[ch][y] + "." for ch in text) + "." for y in range(10)]
    # Schlagschatten 1 Pixel nach rechts unten
    out = [list(r) for r in rows]
    for y in range(9):
        for x in range(len(rows[y]) - 1):
            if rows[y][x] == "X" and rows[y + 1][x + 1] == ".":
                out[y + 1][x + 1] = "m"
    return out
