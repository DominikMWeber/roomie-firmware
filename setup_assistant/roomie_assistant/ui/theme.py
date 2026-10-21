"""Farben: helles Gruen wie das Display des alten Game Boy, dunkelgruene Schrift."""

RESET = "\x1b[0m"

# Farbverlauf fuer Helligkeit 0..255, angelehnt an die vier Game-Boy-Gruentoene
GREEN_RAMP = [(0, (15, 56, 15)), (96, (48, 98, 48)), (192, (194, 214, 150)),
              (255, (236, 246, 218))]


def tint(v):
    """Helligkeit 0..255 -> Gruenton (lineare Interpolation im Verlauf)."""
    for (v0, c0), (v1, c1) in zip(GREEN_RAMP, GREEN_RAMP[1:]):
        if v <= v1:
            f = (v - v0) / (v1 - v0)
            return tuple(round(a + f * (b - a)) for a, b in zip(c0, c1))
    return GREEN_RAMP[-1][1]


def _xterm256(rgb):
    """Naechste Farbe der 256-Farben-Palette (Farbwuerfel 16..231, Graurampe 232..255)."""
    levels = (0, 95, 135, 175, 215, 255)
    candidates = [((levels[r], levels[g], levels[b]), 16 + 36 * r + 6 * g + b)
                  for r in range(6) for g in range(6) for b in range(6)]
    candidates += [((8 + 10 * i,) * 3, 232 + i) for i in range(24)]
    return min(candidates, key=lambda c: sum((a - b) ** 2 for a, b in zip(c[0], rgb)))[1]


def _color(v):
    rgb = tint(v)
    return rgb, _xterm256(rgb)


# Pixelfarben: (truecolor, 256-Farben-Index). "." = Hintergrund, "0".."f" = 16 Helligkeitsstufen.
PALETTE = {".": _color(192)}
for _k in range(16):
    PALETTE["%x" % _k] = _color(17 * _k)
BLACK = PALETTE["0"]
BACKGROUND = PALETTE["."]


def make_color_theme(truecolor):
    def sgr(fg, bg, bold=False):
        s = RESET + ("\x1b[1m" if bold else "")
        if truecolor:
            s += "\x1b[38;2;%d;%d;%dm\x1b[48;2;%d;%d;%dm" % (fg[0] + bg[0])
        else:
            s += "\x1b[38;5;%dm\x1b[48;5;%dm" % (fg[1], bg[1])
        return s

    normal = sgr(BLACK, BACKGROUND)
    inverse = sgr(BACKGROUND, BLACK, bold=True)
    theme = {
        "bg": normal, "frame": normal, "dim": normal, "full": normal,
        "empty": normal, "wipe": normal,
        "title": inverse, "hl": inverse,
        "hint": RESET + "\x1b[2m",
    }
    # Halbblock-Pixel: "p" + obere Pixelfarbe + untere Pixelfarbe
    for top, top_color in PALETTE.items():
        for bottom, bottom_color in PALETTE.items():
            theme["p" + top + bottom] = sgr(top_color, bottom_color)
    return theme


MONO_THEME = {
    "bg": RESET, "frame": RESET, "title": RESET + "\x1b[7m",
    "hl": RESET + "\x1b[7m", "dim": RESET + "\x1b[2m",
    "pixel": RESET,
    "full": RESET, "empty": RESET + "\x1b[2m", "wipe": RESET,
    "hint": RESET + "\x1b[2m",
}
