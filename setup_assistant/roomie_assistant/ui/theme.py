"""Colors: light green like the old Game Boy display, dark green text."""

RESET = "\x1b[0m"

# color ramp for brightness 0..255, based on the four Game Boy greens
GREEN_RAMP = [(0, (15, 56, 15)), (96, (48, 98, 48)), (192, (194, 214, 150)),
              (255, (236, 246, 218))]


def tint(v):
    """Brightness 0..255 -> green tone (linear interpolation along the ramp)."""
    for (v0, c0), (v1, c1) in zip(GREEN_RAMP, GREEN_RAMP[1:]):
        if v <= v1:
            f = (v - v0) / (v1 - v0)
            return tuple(round(a + f * (b - a)) for a, b in zip(c0, c1))
    return GREEN_RAMP[-1][1]


def _xterm256(rgb):
    """Nearest color of the 256-color palette (color cube 16..231, grey ramp 232..255)."""
    levels = (0, 95, 135, 175, 215, 255)
    candidates = [((levels[r], levels[g], levels[b]), 16 + 36 * r + 6 * g + b)
                  for r in range(6) for g in range(6) for b in range(6)]
    candidates += [((8 + 10 * i,) * 3, 232 + i) for i in range(24)]
    return min(candidates, key=lambda c: sum((a - b) ** 2 for a, b in zip(c[0], rgb)))[1]


def _color(v):
    rgb = tint(v)
    return rgb, _xterm256(rgb)


# pixel colors: (truecolor, 256-color index). "." = background, "0".."f" = 16 brightness levels.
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
    # half-block pixels: "p" + top pixel color + bottom pixel color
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
