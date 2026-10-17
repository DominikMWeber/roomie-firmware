"""Pixelgrafik: Maskottchen und Schriftzug."""

# --------------------------------------------------------------------------
# Maskottchen als Pixel-Sprite (nach roomie-logo-small.png), 30x28 Pixel.
# Gezeichnet ist die linke Haelfte, die rechte entsteht durch Spiegeln.
# Je zwei Pixelzeilen ergeben eine Textzeile ("▀" mit Vorder-/Hintergrundfarbe).
# --------------------------------------------------------------------------

SPRITE_LEFT = [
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
]
SPRITE_W = 2 * len(SPRITE_LEFT[0])
SPRITE_ROWS = len(SPRITE_LEFT) // 2


def sprite_pixels(blink, mouth_closed):
    rows = [list(r + r[::-1]) for r in SPRITE_LEFT]
    for y in (6, 7):                        # Glanzlicht nur oben links
        rows[y][SPRITE_W // 2:] = ["m" if c == "l" else c for c in rows[y][SPRITE_W // 2:]]

    def mirrored(y, x, color):
        rows[y][x] = color
        rows[y][SPRITE_W - 1 - x] = color

    if blink:
        for y in range(10, 16):
            for x in range(8, 14):
                mirrored(y, x, "m")
        for x in range(9, 13):
            mirrored(13, x, "X")
    if mouth_closed:
        for y in range(17, 21):
            for x in range(9, 15):
                mirrored(y, x, "m")
        mirrored(18, 9, "X")
        mirrored(19, 10, "X")
        for x in range(11, 15):
            mirrored(20, x, "X")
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
