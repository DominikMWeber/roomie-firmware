"""Erzeugt das Maskottchen (SPRITE, BLINK, MOUTH_CLOSED in roomie_assistant/ui/sprites.py)
aus roomie-logo-small.png: 16 Graustufen, geglaettete Kanten.

    uv run --with pillow --with numpy python tools/make_sprite.py          # Quelltext ausgeben
    uv run --with pillow --with numpy python tools/make_sprite.py out.png  # Vorschau der 3 Frames
"""
import sys
from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

LOGO = Path(__file__).resolve().parent.parent / 'roomie-logo-small.png'
TH, ER, SH, BG = 40, 2, 0.8, 192   # Hoehe in Pixeln, Rand schrumpfen, Nachschaerfen, Buehnengrau
BODY = (6, 196, 184)
OUTLINE = (2, 60, 74)


def load(blink=False, closed=False):
    img = Image.open(LOGO).convert('RGB')
    d = ImageDraw.Draw(img)
    if blink:
        for cx in (119.5, 178):
            d.ellipse((cx - 19, 81, cx + 19, 123), fill=BODY)
            d.arc((cx - 15, 88, cx + 15, 112), 15, 165, fill=OUTLINE, width=7)
    if closed:
        d.ellipse((108, 120, 190, 158), fill=BODY)
        d.arc((112, 104, 186, 140), 25, 155, fill=OUTLINE, width=6)
    return np.asarray(img).astype(float)


def mask_of(im):
    H0, W0, _ = im.shape
    light = (im.min(axis=2) > 185) & (np.ptp(im, axis=2) < 40)
    bg = np.zeros((H0, W0), bool)
    q = deque([(0, 0), (0, W0 - 1), (H0 - 1, 0), (H0 - 1, W0 - 1)])
    while q:
        y, x = q.popleft()
        if 0 <= y < H0 and 0 <= x < W0 and not bg[y, x] and light[y, x]:
            bg[y, x] = True
            q.extend([(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)])
    mask = ~bg
    mask[221:] = False                       # Schriftzug abschneiden
    mask = np.asarray(Image.fromarray(mask.astype(np.uint8) * 255)
                      .filter(ImageFilter.MinFilter(2 * ER + 1))) > 0
    return mask


def render(im, mask, box):
    y0, y1, x0, x1 = box
    r, g, b = im[..., 0], im[..., 1], im[..., 2]
    L = 0.299 * r + 0.587 * g + 0.114 * b
    pts = [(0, 0), (50, 0), (140, 105), (195, 165), (235, 240), (255, 255)]
    grey = np.interp(L, [p[0] for p in pts], [p[1] for p in pts])
    grey[(r > 170) & (b < 90) & (g > 120)] = 215          # Zunge
    scale = TH / (y1 - y0)
    TW = round((x1 - x0) * scale)
    a = Image.fromarray((mask[y0:y1, x0:x1] * 255).astype(np.uint8))
    pm = Image.fromarray((grey * mask)[y0:y1, x0:x1].astype(np.float32), mode='F')
    A = np.asarray(a.resize((TW, TH), Image.BOX)).astype(float) / 255
    P = np.asarray(pm.resize((TW, TH), Image.BOX)).astype(float)
    out = P + (1 - A) * BG
    pad = np.pad(out, 1, mode='edge')
    blur = sum(pad[dy:dy + TH, dx:dx + TW] * w for dy, dx, w in
               [(1, 1, .4), (0, 1, .15), (2, 1, .15), (1, 0, .15), (1, 2, .15)])
    out = np.clip(out + SH * (out - blur), 0, 255)
    rows = []
    for y in range(TH):
        rows.append("".join("." if A[y, x] < 0.08 else "%x" % round(out[y, x] / 17)
                            for x in range(TW)))
    return keep_largest(rows)


def keep_largest(rows):
    """Einzelne Streupixel (Stickerschatten) entfernen."""
    h, w = len(rows), len(rows[0])
    seen, comps = set(), []
    for y in range(h):
        for x in range(w):
            if rows[y][x] != "." and (y, x) not in seen:
                comp, q = [], [(y, x)]
                seen.add((y, x))
                while q:
                    cy, cx = q.pop()
                    comp.append((cy, cx))
                    for ny, nx in ((cy + 1, cx), (cy - 1, cx), (cy, cx + 1), (cy, cx - 1)):
                        if 0 <= ny < h and 0 <= nx < w and rows[ny][nx] != "." and (ny, nx) not in seen:
                            seen.add((ny, nx))
                            q.append((ny, nx))
                comps.append(comp)
    keep = set(max(comps, key=len))
    return ["".join(c if (y, x) in keep else "." for x, c in enumerate(r)) for y, r in enumerate(rows)]


base_im = load()
mask = mask_of(base_im)
ys, xs = np.nonzero(mask)
box = (ys.min(), ys.max() + 1, xs.min(), xs.max() + 1)
base = render(base_im, mask, box)
blink = render(load(blink=True), mask, box)
closed = render(load(closed=True), mask, box)


def patch(frame):
    out = []
    for y, (a, b) in enumerate(zip(base, frame)):
        diff = [x for x in range(len(a)) if a[x] != b[x]]
        if diff:
            out.append((y, diff[0], b[diff[0]:diff[-1] + 1]))
    return out


if not sys.argv[1:]:
    print("SPRITE = [")
    for r in base:
        print('    "%s",' % r)
    print("]")
    for name, fr in (("BLINK", blink), ("MOUTH_CLOSED", closed)):
        print("%s = [" % name)
        for y, x, s in patch(fr):
            print('    (%d, %d, "%s"),' % (y, x, s))
        print("]")
else:
    from PIL import Image as I
    s = 9
    frames = [base, blink, closed]
    c = I.new('RGB', (len(base[0]) * s * 3 + 20, TH * s), (255, 255, 255))
    for k, fr in enumerate(frames):
        for y, r in enumerate(fr):
            for x, ch in enumerate(r):
                v = BG if ch == "." else int(ch, 16) * 17
                c.paste((v, v, v), (k * (len(base[0]) * s + 10) + x * s, y * s,
                                    k * (len(base[0]) * s + 10) + x * s + s, y * s + s))
    c.save(sys.argv[1])
