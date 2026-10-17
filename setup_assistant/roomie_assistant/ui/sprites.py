"""Pixelgrafik: Maskottchen und Schriftzug."""

# --------------------------------------------------------------------------
# Maskottchen als Pixel-Sprite (nach roomie-logo-small.png), 40x40 Pixel.
# Gezeichnet ist die linke Haelfte, die rechte entsteht durch Spiegeln.
# Je zwei Pixelzeilen ergeben eine Textzeile ("▀" mit Vorder-/Hintergrundfarbe).
# --------------------------------------------------------------------------

SPRITE_LEFT = [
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
]
SPRITE_W = 2 * len(SPRITE_LEFT[0])
SPRITE_ROWS = len(SPRITE_LEFT) // 2


def sprite_pixels(blink, mouth_closed):
    rows = [list(r + r[::-1]) for r in SPRITE_LEFT]
    for y in (9, 10):                       # Glanzlicht nur oben links
        rows[y][SPRITE_W // 2:] = ["m" if c == "l" else c for c in rows[y][SPRITE_W // 2:]]

    def mirrored(y, x, color):
        rows[y][x] = color
        rows[y][SPRITE_W - 1 - x] = color

    if blink:
        for y in range(12, 20):
            for x in range(11, 19):
                mirrored(y, x, "m")
        for x in range(12, 18):
            mirrored(16, x, "X")
    if mouth_closed:
        for y in range(21, 27):
            for x in range(13, 20):
                mirrored(y, x, "m")
        mirrored(22, 13, "X")
        mirrored(23, 14, "X")
        for x in range(15, 20):
            mirrored(24, x, "X")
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
