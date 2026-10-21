"""Text-Markup, Zeilenumbruch und Zeichenflaeche."""

from .theme import RESET

# --------------------------------------------------------------------------
# Text: **fett** / *kursiv* werden hervorgehoben, Umbruch wortweise; mehrere Leerzeichen
# hintereinander bleiben innerhalb einer Zeile erhalten (zum Ausrichten von Listen)
# --------------------------------------------------------------------------

def parse_markup(text, base="bg", highlight="hl"):
    tokens = []
    style = base
    i = 0
    while i < len(text):
        if text.startswith("**", i):
            style = highlight if style == base else base
            i += 2
        elif text[i] == "*":
            style = highlight if style == base else base
            i += 1
        else:
            tokens.append((text[i], style))
            i += 1
    return tokens


def wrap_tokens(tokens, width):
    paragraphs = [[]]
    for tok in tokens:
        if tok[0] == "\n":
            paragraphs.append([])
        else:
            paragraphs[-1].append(tok)

    lines = []
    for para in paragraphs:
        words, cur, gap = [], [], 0         # gap: Leerzeichen vor dem Wort
        for tok in para:
            if tok[0] == " ":
                if cur:
                    words.append((gap, cur))
                    cur, gap = [], 0
                gap += 1
            else:
                cur.append(tok)
        if cur:
            words.append((gap, cur))

        line = []
        for gap, word in words:
            while len(word) > width:
                if line:
                    lines.append(line)
                    line = []
                lines.append(word[:width])
                word = word[width:]
            if not word:
                continue
            if not line:
                line = list(word)
            elif len(line) + gap + len(word) <= width:
                space_style = line[-1][1] if line[-1][1] == word[0][1] else "bg"
                line.extend([(" ", space_style)] * gap)
                line.extend(word)
            else:
                lines.append(line)
                line = list(word)
        lines.append(line)
    return lines


def plain(text, style="bg"):
    return [(ch, style) for ch in text]

# --------------------------------------------------------------------------
# Zeichenflaeche
# --------------------------------------------------------------------------

class Canvas:
    def __init__(self, width, height):
        self.width = width
        self.height = height
        self.chars = [[" "] * width for _ in range(height)]
        self.styles = [["bg"] * width for _ in range(height)]

    def put(self, row, col, text, style="bg"):
        self.put_tokens(row, col, plain(text, style))

    def put_tokens(self, row, col, tokens):
        if not 0 <= row < self.height:
            return
        for i, (ch, style) in enumerate(tokens):
            c = col + i
            if 0 <= c < self.width:
                self.chars[row][c] = ch
                self.styles[row][c] = style

    def fill_row(self, row, style):
        for c in range(self.width):
            self.styles[row][c] = style

    def box(self, top, left, height, width, title=None, single=False):
        """Doppelrahmen (Standard); single=True: einfacher Rahmen, Titel nicht invertiert."""
        tl, h, tr, v, bl, br = "┌─┐│└┘" if single else "╔═╗║╚╝"
        self.put(top, left, tl + h * (width - 2) + tr, "frame")
        for r in range(top + 1, top + height - 1):
            self.put(r, left, v + " " * (width - 2) + v, "frame")
            self.put(r, left + 1, " " * (width - 2), "bg")
        self.put(top + height - 1, left, bl + h * (width - 2) + br, "frame")
        if title:
            self.put(top, left + 2, " %s " % title, "bg" if single else "title")

    def render(self, theme, left=0, top=0):
        """ANSI-Ausgabe des ganzen Bildes, mit der linken oberen Ecke bei (left, top)."""
        out = []
        for r in range(self.height):
            cur = None
            parts = []
            for c in range(self.width):
                style = self.styles[r][c]
                if style != cur:
                    parts.append(theme[style])
                    cur = style
                parts.append(self.chars[r][c])
            parts.append(RESET + "\x1b[K")
            out.append("".join(parts))
        if left == top == 0:
            return "\x1b[H" + "\n".join(out)
        return "".join("\x1b[%d;%dH%s" % (top + r + 1, left + 1, line)
                       for r, line in enumerate(out))
