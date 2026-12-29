"""Colours for the loading screen, over the original's own pixels. It writes
art/loading/screen.png, which git ignores.

    python3 tools/art/loading.py
    tools/masks.py palette loading art/loading/screen.png
    tools/masks.py make loading
"""
import os
import sys

import numpy as np
from PIL import Image

from kit import ROOT, c3, rgb

PLACE = 251


def main():
    d = open(os.path.join(ROOT, 'original', 'MSPACMAN.TAP'), 'rb').read()[PLACE:PLACE + 6912]
    on = np.zeros((192, 256), bool)
    ink = np.zeros((192, 256), int)
    paper = np.zeros((192, 256), int)
    for y in range(192):
        for x in range(256):
            at = (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3
            a = d[6144 + (y >> 3) * 32 + (x >> 3)]
            on[y, x] = d[at] >> (7 - (x & 7)) & 1
            ink[y, x], paper[y, x] = a & 7, a >> 3 & 7
    colour = np.where(on, ink, paper)
    ramps = {
        0: '000 001 001 002 002 102 103 103',
        7: '223 334 445 556 667 777 777 777', 6: '310 520 630 740 750 760 774 777',
        2: '200 300 400 500 600 700 733 755', 5: '012 023 134 145 256 267 467 677',
        3: '202 303 404 505 606 707 737 757', 4: '010 020 030 140 250 360 463 675', 1: '001 002 003 004 005 006 226 446',
    }
    table, first = [], {}
    for k, text in ramps.items():
        first[k] = len(table)
        table += [c3(t) for t in text.split()]
    Y, X = np.mgrid[0:192, 0:256].astype(float)
    same = lambda dy, dx: np.roll(np.roll(colour, dy, 0), dx, 1) == colour
    # light from the top left on every shape, and a slow change from its top to its foot
    lit = (~same(1, 0)).astype(int) * 2 + (~same(0, 1)).astype(int) - (~same(-1, 0)).astype(int) * 2 - (~same(0, -1)).astype(int)
    tone = np.zeros((192, 256))
    for k in range(1, 8):
        here = colour == k
        run = np.zeros((192, 256))
        for y in range(1, 192):
            run[y] = np.where(here[y] & here[y - 1], run[y - 1] + 1, 0)
        tone = np.where(here, 5.2 - np.minimum(run, 40) * .07 + lit * .9, tone)
    halo = np.hypot((X - 128) / 150, (Y - 84) / 95)
    ground = colour == 0
    beam = np.sin(np.arctan2(Y - 84, X - 128) * 14) > 0
    tone = np.where(ground, 6.6 - halo * 6.2 + beam * .8, tone)
    near = np.zeros((192, 256), bool)               # a shadow, down and to the right
    for s in (1, 2):
        near |= np.roll(np.roll(~ground, s, 0), s, 1)
    tone = np.where(ground & near, 0, tone)
    a = np.zeros((192, 256), np.uint8)
    for k in range(8):
        a = np.where(colour == k, first[k] + np.clip(np.round(tone), 0, 7).astype(int), a)
    im = Image.fromarray(a.astype(np.uint8), 'P')
    im.putpalette([v for c in table + [(0, 0, 0)] * (256 - len(table)) for v in rgb(c)])
    os.makedirs(os.path.join(ROOT, 'art', 'loading'), exist_ok=True)
    im.save(os.path.join(ROOT, 'art', 'loading', 'screen.png'))
    if len(sys.argv) > 1:
        im.convert('RGB').resize((768, 576), 0).save(sys.argv[1])


main()
