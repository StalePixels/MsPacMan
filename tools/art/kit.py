"""What the painting programs share: colours of 3 bits, pictures of indexes, sheets."""
import math
import os

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def c3(text):
    """'753' is red 7, green 5, blue 3."""
    return tuple(int(k) for k in text)


def rgb(c):
    return tuple(round(k * 255 / 7) for k in c)


def nxp(colours):
    """The 9-bit palette as the Next takes it: RRRGGGBB, then the low blue bit."""
    out = bytearray()
    for r, g, b in colours:
        if (r << 5 | g << 2 | b >> 1) == 0xE3:      # Layer 2 hides this colour
            g += 1
        out += bytes((r << 5 | g << 2 | b >> 1, b & 1))
    return bytes(out)


def sheet(path, pictures, zoom=6, columns=8, back=(24, 24, 40)):
    """pictures: (indexes, colours, transparent) of any sizes."""
    w = max(p[0].shape[1] for p in pictures) + 2
    h = max(p[0].shape[0] for p in pictures) + 2
    rows = (len(pictures) + columns - 1) // columns
    im = Image.new('RGB', (w * columns, h * rows), back)
    for n, (a, colours, clear) in enumerate(pictures):
        for y in range(a.shape[0]):
            for x in range(a.shape[1]):
                if a[y, x] != clear:
                    im.putpixel((n % columns * w + x + 1, n // columns * h + y + 1), rgb(colours[a[y, x]]))
    im = im.resize((im.width * zoom, im.height * zoom), 0)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


def pixels(text, key):
    """A picture from lines of characters."""
    lines = [l for l in text.strip('\n').split('\n')]
    w = max(map(len, lines))
    return np.array([[key[k] for k in l.ljust(w, '.')] for l in lines], np.uint8)
