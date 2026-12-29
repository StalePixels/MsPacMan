"""The walls of the 4 mazes. A cell is 10x10 pixels, and its picture depends on the 8
cells around it: 47 pictures for each maze. The mazes themselves are in the player's
file.

Indexes: 16 floor, 17 shadow on it, 18 to 29 the wall from dark to light, 30 and 31 its
edge, 32 to 34 the door, 35 to 37 a dot.
"""
import sys
from functools import lru_cache

import numpy as np
from PIL import Image

from kit import c3, rgb

CELL = 10
FINE = 4
AROUND = [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)]     # bits 0 to 7


def plain(bits):
    """A corner counts only when both of its sides are walls."""
    n, w, e, s = bits >> 1 & 1, bits >> 3 & 1, bits >> 4 & 1, bits >> 6 & 1
    for bit, both in ((0, n and w), (2, n and e), (5, s and w), (7, s and e)):
        if not both:
            bits &= ~(1 << bit)
    return bits


KINDS = sorted({plain(b) for b in range(256)})
KIND_OF = [KINDS.index(plain(b)) for b in range(256)]
MARGIN, ROUND = 1.9, 3.1


@lru_cache(None)
def shape(bits):
    """How deep each fine point of the cell is in the wall, or a negative number."""
    n = 3 * CELL * FINE
    s = (np.arange(n) + .5) / FINE - CELL
    X, Y = np.meshgrid(s, s)
    out = np.full((n, n), 99.)
    for k, (dy, dx) in enumerate(AROUND):
        if bits >> k & 1:
            continue
        # an open cell goes on outwards, for ever
        x0, x1 = (dx * CELL if dx >= 0 else -99), ((dx + 1) * CELL if dx <= 0 else 99)
        y0, y1 = (dy * CELL if dy >= 0 else -99), ((dy + 1) * CELL if dy <= 0 else 99)
        gx = np.maximum(np.maximum(x0 - X, X - x1), 0)
        gy = np.maximum(np.maximum(y0 - Y, Y - y1), 0)
        out = np.minimum(out, np.hypot(gx, gy))
    core = out >= MARGIN + ROUND - .15          # half a fine point: a wall of one cell has only its middle
    close = core & (X > -6) & (X < 16) & (Y > -6) & (Y < 16)
    cx, cy = X[close], Y[close]
    a, b = CELL * FINE - 8, 2 * CELL * FINE + 8
    px, py = X[a:b, a:b], Y[a:b, a:b]
    near = np.sqrt(((px[..., None] - cx) ** 2 + (py[..., None] - cy) ** 2).min(-1)) if close.any() else np.full(px.shape, 99.)
    inside = core[a:b, a:b]
    deep = np.where(inside, ROUND + out[a:b, a:b] - MARGIN - ROUND, ROUND - near)
    return px, py, deep


def shade(theme, px, py, deep):
    gy, gx = np.gradient(deep)
    size = np.hypot(gx, gy) + 1e-6
    light = (gx * .6 + gy * .8) / size * np.clip(1.35 - deep / 3.4, 0, 1)      # the slope to the light, + is lit
    x, y = np.floor(px).astype(int) % CELL, np.floor(py).astype(int) % CELL
    if theme == 0:              # a red tube with a cream edge
        v = 5.5 + light * 5
        v = np.where((deep > 1.8) & (light > .55), 11, v)
        edge = deep < 1.05
        e = np.where(light > -.2, 30, 31)
    elif theme == 1:            # ice: clear steps
        v = 5 + np.sign(light) * (np.abs(light) > .3) * 3 + np.where(deep > 3.4, 1.5, 0)
        v = np.where((deep > 3.2) & ((x + y) % 10 == 3), 9, v)
        edge = deep < .8
        e = np.where(light > 0, 30, 31)
    elif theme == 2:            # gold bricks
        joint = (y % 5 == 4) | np.where(y < 5, x == 9, x == 4)
        v = 6.5 + light * 4 - joint * 3 + ((y % 5 == 0) & ~joint) * 1.5
        edge = deep < .9
        e = np.where(light > -.1, 30, 31)
    else:                       # a deep blue wall with a light tube on its edge
        v = np.where(deep < 2.3, 1, 3 + ((x ^ y) & 1) * .0 + np.clip(light, 0, 1) * 2)
        v = np.where((deep > 3.6) & (x % 5 == 2) & (y % 5 == 2), 6, v)
        edge = deep < 1.35
        e = np.where(light > -.35, 30, 31)
    return np.where(edge, e, 18 + np.clip(np.round(v), 0, 11).astype(int))


def tile(theme, bits):
    px, py, deep = shape(bits)
    a = np.full(deep.shape, 16)
    back = np.roll(np.roll(deep, 8, 0), 5, 1)       # the shadow, 2 pixels down and 1 to the right
    a[back > .3] = 17
    wall = deep > 0
    a[wall] = shade(theme, px, py, deep)[wall]
    a = a[8:-8, 8:-8]
    out = np.zeros((CELL, CELL), np.uint8)
    for y in range(CELL):
        for x in range(CELL):
            part = a[y * FINE:(y + 1) * FINE, x * FINE:(x + 1) * FINE].ravel()
            n = np.bincount(part, minlength=40)
            solid = n[18:].sum()
            if solid * 2 >= FINE * FINE:
                n[:18] = 0
            elif solid:
                n[18:] = 0
            out[y, x] = n.argmax()
    return out


# Each: 16 floor, 17 shadow, 18-29 wall, 30 31 edge, 32-34 door, 35-37 dot
THEMES = [
    '001 000 200 300 400 500 500 600 611 711 722 733 755 776 776 643 777 757 535 753 775 777',
    '001 000 012 023 034 035 045 056 156 267 367 467 577 777 777 256 773 762 640 773 776 777',
    '100 000 210 310 420 420 530 630 640 750 750 761 773 777 775 642 746 727 515 577 677 777',
    '001 000 001 002 003 013 014 025 036 047 157 267 367 577 077 046 773 751 630 755 776 777',
]


def colours(theme):
    return [c3(k) for k in THEMES[theme].split()]


def every_tile():
    """For each maze, 47 walls."""
    out = []
    for theme in range(4):
        out += [tile(theme, k) for k in KINDS]
    return out


if __name__ == '__main__':
    sys.path.insert(0, sys.argv[1])         # test/speccy, for the look at whole mazes
    from speccy import Original
    m = Original().mem
    big = Image.new('RGB', (640 + 8, 480 + 8))
    pics = every_tile()
    for k in range(4):
        at = 0x8000 + k * 0x600 + 0x300
        wall = lambda r, c: 1 <= r < 23 and 1 <= c < 32 and not m[at + r * 32 + c] & 0x40 and m[at + r * 32 + c] != (4, 6, 2, 7)[k]
        cs = colours(k)
        im = np.full((240, 320), 16, np.uint8)
        for r in range(24):
            for c in range(33):
                if wall(r, c):
                    bits = sum(wall(r + dy, c + dx) << n for n, (dy, dx) in enumerate(AROUND))
                    t = pics[k * 47 + KIND_OF[bits]]
                    x = c * 10 - 5
                    im[r * 10:r * 10 + 10, x:x + 10] = t
        a = np.array([rgb(cs[max(0, i - 16)]) if i >= 16 else (0, 0, 0) for i in range(38)], np.uint8)[im]
        big.paste(Image.fromarray(a), (k % 2 * 328, k // 2 * 248))
    big = big.resize((big.width * 2, big.height * 2), 0)
    big.save(sys.argv[2])
