"""Erzeugt den Schriftzug (WORDMARK in roomie_assistant/ui/sprites.py) aus dem "roomie" in
roomie-logo-small.png: 16 Graustufen, geglaettete Kanten.

    uv run --with pillow --with numpy python tools/make_wordmark.py          # Quelltext ausgeben
    uv run --with pillow --with numpy python tools/make_wordmark.py out.png  # Vorschau
"""
import sys
from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image

LOGO = Path(__file__).resolve().parent.parent / 'roomie-logo-small.png'
TH, BG = 14, 192            # Hoehe in Pixeln (7 Textzeilen), Buehnengrau
Y0, Y1 = 207, 261           # Schriftzeile; oberhalb: Fuesse des Maskottchens


def text_mask():
    """Deckung 0..1 der dunklen Schrift; nur Teile, die ganz zwischen Y0 und Y1 liegen."""
    im = np.asarray(Image.open(LOGO).convert('RGB')).astype(float)
    L = im.mean(axis=2)
    cover = np.clip((215 - L) / (215 - 75), 0, 1)
    cover[Y1:] = 0
    dark = cover > 0.5
    keep = np.zeros_like(dark)
    seen = np.zeros_like(dark)
    H0, W0 = dark.shape
    for y, x in zip(*np.nonzero(dark[Y0:])):
        y += Y0
        if seen[y, x]:
            continue
        comp, q = [], deque([(y, x)])
        seen[y, x] = True
        while q:
            cy, cx = q.popleft()
            comp.append((cy, cx))
            for ny, nx in ((cy + 1, cx), (cy - 1, cx), (cy, cx + 1), (cy, cx - 1)):
                if 0 <= ny < H0 and 0 <= nx < W0 and dark[ny, nx] and not seen[ny, nx]:
                    seen[ny, nx] = True
                    q.append((ny, nx))
        if min(c[0] for c in comp) >= Y0:
            for c in comp:
                keep[c] = True
    # Kantenpixel (Antialiasing) direkt neben der Schrift mitnehmen
    grow = keep.copy()
    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        grow |= np.roll(keep, (dy, dx), axis=(0, 1))
    return cover * grow


def render():
    cover = text_mask()
    ys, xs = np.nonzero(cover > 0.5)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    TW = round((x1 - x0) * TH / (y1 - y0))
    c = Image.fromarray(cover[y0:y1, x0:x1].astype(np.float32), mode='F')
    A = np.asarray(c.resize((TW, TH), Image.BOX)).astype(float)
    out = (1 - A) * BG
    rows = ["".join("." if A[y, x] < 0.2 else "%x" % round(out[y, x] / 17)
                    for x in range(TW)) for y in range(TH)]
    # leere Randspalten weg, sonst sitzt der Schriftzug nicht mittig
    used = [x for x in range(TW) if any(r[x] != "." for r in rows)]
    return [r[used[0]:used[-1] + 1] for r in rows]


rows = render()
if not sys.argv[1:]:
    print("WORDMARK = [")
    for r in rows:
        print('    "%s",' % r)
    print("]")
else:
    s = 9
    c = Image.new('RGB', (len(rows[0]) * s, TH * s))
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            v = BG if ch == "." else int(ch, 16) * 17
            c.paste((v, v, v), (x * s, y * s, x * s + s, y * s + s))
    c.save(sys.argv[1])
