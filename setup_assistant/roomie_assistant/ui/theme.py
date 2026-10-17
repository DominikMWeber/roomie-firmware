"""Farben: grauer Hintergrund, schwarze Schrift."""

RESET = "\x1b[0m"

# Pixelfarben des Maskottchens: (truecolor, 256-Farben-Index). "." = Hintergrund.
PALETTE = {
    ".": ((192, 192, 192), 250),
    "X": ((0, 0, 0), 16),
    "d": ((72, 72, 72), 238),
    "m": ((120, 120, 120), 243),
    "l": ((168, 168, 168), 248),
    "y": ((224, 224, 224), 253),
    "w": ((255, 255, 255), 231),
}
BLACK = PALETTE["X"]
GREY = PALETTE["."]


def make_grey_theme(truecolor):
    def sgr(fg, bg, bold=False):
        s = RESET + ("\x1b[1m" if bold else "")
        if truecolor:
            s += "\x1b[38;2;%d;%d;%dm\x1b[48;2;%d;%d;%dm" % (fg[0] + bg[0])
        else:
            s += "\x1b[38;5;%dm\x1b[48;5;%dm" % (fg[1], bg[1])
        return s

    normal = sgr(BLACK, GREY)
    inverse = sgr(GREY, BLACK, bold=True)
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
