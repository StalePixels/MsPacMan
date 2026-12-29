"""Two whole screens of 320x256, and the clapperboard. All of it is our own.

Indexes 0 to 15 are the inks of the texts, the same in every scene. A scene has its
colours from 16 on. 240 to 242 are the bulbs: the game moves the light round.
"""
import math
import sys

import numpy as np

from kit import c3, rgb
from PIL import Image

W, H = 320, 256
# 0 black, then 3 of each from light to dark: white, yellow, cyan, green, red
INKS = [c3(k) for k in '000 777 667 556 775 760 640 577 367 257 575 373 252 755 733 611'.split()]
BULBS = 240


class Scene:
    def __init__(self):
        self.a = np.zeros((H, W), np.uint8)
        self.colours = list(INKS)

    def ramp(self, text):
        first = len(self.colours)
        self.colours += [c3(k) for k in text.split()]
        return first, len(self.colours) - first

    def paint(self, where, ramp, value):
        """value 0 to 1 along the ramp."""
        first, n = ramp
        v = first + np.clip((value * n).astype(int), 0, n - 1)
        self.a = np.where(where, v, self.a).astype(np.uint8)

    def palette(self):
        p = self.colours + [(0, 0, 0)] * (256 - len(self.colours))
        p[BULBS:BULBS + 3] = [c3('775'), c3('750'), c3('520')]
        return p


Y, X = np.mgrid[0:H, 0:W].astype(float)


def bulbs(s, x, y, phase, socket):
    d = np.hypot(X - x, Y - y)
    s.paint(d < 5.6, socket, np.clip((5.6 - d) / 5.6 * 1.2 - (Y - y + X - x) * .03, 0, .99))
    s.a[d < 3.6] = BULBS + phase
    s.a[int(y) - 2, int(x) - 1] = 1
    s.a[int(y) - 1, int(x) - 2] = 1


def title():
    s = Scene()
    sky = s.ramp('000 001 001 002 102 102 103 203 203 204 304')
    far = np.hypot((X - 160) / 200, (Y - 66) / 120)
    s.paint(X >= 0, sky, 1.05 - far)
    ray = np.sin(np.arctan2(Y - 66, X - 160) * 12) > 0
    s.paint(ray & (Y < 256), sky, 1.18 - far)
    # the frame: a rail of brass around the screen, with bulbs
    rail = s.ramp('200 310 420 530 640 750 762 775')
    inner = np.minimum(np.minimum(X, W - 1 - X), np.minimum(Y - 12, H - 1 - Y))
    band = (inner >= 0) & (inner < 14)
    s.paint(band, rail, .52 - np.abs(inner - 6.5) / 6.5 * .5 + (inner < 2) * .3)
    s.paint(band & ((inner < 1) | (inner >= 13)), rail, inner * 0 + .02)
    socket = s.ramp('100 200 210 310')
    n = 0
    spots = [(x, 19) for x in range(8, 312, 16)] + [(312, y) for y in range(19, 248, 15)] + \
            [(x, 248) for x in range(312 - 16, 0, -16)] + [(8, y) for y in range(248 - 15, 24, -15)]
    for n, (x, y) in enumerate(spots):
        bulbs(s, x, y, n % 3, socket)
    s.a[:12] = 0                                    # the scores
    # a board for the menu
    board = s.ramp('001 002 012 103 214 325')
    inside = (np.abs(X - 160) < 108) & (Y > 86) & (Y < 224)
    edge = np.minimum(108 - np.abs(X - 160), np.minimum(Y - 86, 224 - Y))
    s.paint(inside, board, X * 0)
    s.board = board[0]
    s.paint(inside & (edge < 2.5), board, np.where(X + Y < 320, .95, .7))
    s.paint(inside & (edge >= 2.5) & (edge < 3.5), board, X * 0)
    return s


def stage():
    s = Scene()
    back = s.ramp('001 001 101 102 102 102 103 203 203 204')
    spot = np.minimum(np.hypot((X - 160) / 150, (Y - 130) / 105), 1.3)
    s.paint(X >= 0, back, .98 - spot * .85)
    # the boards
    wood = s.ramp('100 200 210 310 320 420 430 530 641')
    floor = Y >= 222
    deep = (Y - 222) / 34 + .25
    plank = (X - 160) / deep / 15
    light = .55 - np.abs(X - 160) / 320 + (np.floor(plank) % 2) * .12 + deep * .14
    s.paint(floor, wood, light)
    s.paint(floor & (np.abs(plank - np.round(plank)) < .055 / deep), wood, X * 0 + .12)
    s.paint((Y >= 222) & (Y < 224), wood, X * 0 + .95)
    s.paint(Y >= 250, wood, .2 - (Y - 250) * .03)
    # curtains
    red = s.ramp('100 200 200 300 300 400 500 500 600 611 722')
    for side in (0, 1):
        x = X if side == 0 else W - 1 - X
        gather = 36 + 10 * np.clip((Y - 170) / 80, 0, 1) ** 2 + 8 * np.clip((60 - Y) / 60, 0, 1)
        folds = np.sin(x / gather * 4.5 * math.pi * 2 - .6)
        tone = .5 + .42 * folds - .15 * (x / gather > .93)
        where = (x < gather) & (Y < 240)
        s.paint(where, red, tone)
        s.paint(where & (x > gather - 1.2), red, X * 0)
        tie = where & (Y > 150) & (Y < 158)
        gold = s.ramp('310 520 640 751 774')
        s.paint(tie, gold, .5 + .45 * np.sin(x * 1.6) - (Y - 154) * .05)
        s.paint((x >= gather) & (x < gather + 5) & (Y < 222), back, .35 - spot * .3)
    # the valance, with a fringe
    hang = 25 + 7 * np.abs(np.sin(X / 40 * math.pi))
    folds = np.sin(X / 40 * math.pi * 6) * np.clip(Y / 20, .25, 1)
    s.paint(Y < hang, red, .5 + .4 * folds - (Y < 3) * .3)
    s.paint((Y >= hang) & (Y < hang + 4), gold, .6 + .4 * np.sin(X * 2.1) - (Y - hang) * .1)
    s.paint((Y >= hang + 4) & (Y < hang + 6), back, X * 0 + .02)
    return s


def clapper():
    """3 pictures of 56x44: open, half open, shut. Index 255 is clear."""
    light, mid, dark, line, grey = 1, 2, 3, 0, 9
    out = []
    for angle in (19, 10, 0):
        a = np.full((44, 56), 255, np.uint8)
        y, x = np.mgrid[0:44, 0:56].astype(float)
        a[18:44, 2:54] = line                       # the board
        a[19:43, 3:53] = 7 + 2
        a[20:42, 4:52] = 0
        a[27, 4:52] = 3
        a[38, 4:52] = 3
        stripe = lambda u: np.where((u // 6).astype(int) % 2 == 0, light, 14)
        bar = (y >= 19) & (y < 26) & (x >= 3) & (x < 53)
        a = np.where(bar, stripe(x + (y - 19) + 60), a)
        t = math.radians(angle)                     # the arm turns about its left end
        u = (x - 4) * math.cos(t) - (y - 18) * math.sin(t)
        v = (x - 4) * math.sin(t) + (y - 18) * math.cos(t)
        arm = (u >= -1) & (u < 50) & (v > -8) & (v <= 0)
        a = np.where(arm, 0, a)
        a = np.where(arm & (u >= 0) & (u < 49) & (v > -7) & (v <= -1), stripe(u - v + 60), a)
        a = np.where(np.hypot(x - 6, y - 18) < 2.6, 5, a)
        out.append(a.astype(np.uint8))
    return out


def show(s, path):
    p = np.array([rgb(c) for c in s.palette()], np.uint8)
    im = Image.fromarray(p[s.a])
    im.resize((W * 2, H * 2), 0).save(path)
    print(path, len(s.colours), 'colours')


if __name__ == '__main__':
    show(title(), sys.argv[1] + '/title.png')
    show(stage(), sys.argv[1] + '/stage.png')
    from kit import sheet
    sheet(sys.argv[1] + '/clapper.png', [(a, INKS + [(0, 0, 0)] * 240, 255) for a in clapper()], 6, 3)
