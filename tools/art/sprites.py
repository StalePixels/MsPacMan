"""The characters: 16x16 pictures with 4 bits for a pixel, all of them our own.

Pixel 0 is transparent. Each picture belongs to one group of 16 colours.
"""
import math
import sys

import numpy as np

from kit import c3, pixels, sheet

# ---- the groups of colours ----
# 1 dark line, 2 to 5 body from dark to light, 6 glint, 7 eye white, 8 eye dark, 9 to 11 red, 12 to 14 blue, 15 pink
YELLOW = [c3(k) for k in ('000', '210', '520', '640', '760', '774', '777', '777', '013', '400', '700', '733', '014', '037', '257', '746')]


def ghost(dark, mid, main, light, shine):
    return [c3(k) for k in ('000', '000', dark, mid, main, light, shine, '777', '027', '556', '777', '777', '777', '777', '777', '777')]


GROUPS = [
    YELLOW,
    ghost('304', '516', '727', '747', '767'),       # Pinky, magenta
    ghost('410', '620', '740', '762', '775'),       # Sue, amber
    ghost('030', '140', '260', '473', '675'),       # Inky, green
    ghost('300', '500', '700', '732', '755'),       # Blinky, red
    [c3(k) for k in ('000', '001', '003', '014', '026', '147', '367', '775', '733', '000', '000', '000', '000', '000', '000', '000')],  # scared
    [c3(k) for k in ('000', '222', '444', '555', '666', '777', '777', '700', '700', '000', '000', '000', '000', '000', '000', '000')],  # its end
    # fruit: 1 line, 2-4 red, 5-7 green, 8-9 brown, 10-12 yellow, 13 white, 14 orange, 15 dark red
    [c3(k) for k in ('000', '100', '500', '700', '744', '020', '140', '361', '310', '530', '640', '760', '775', '777', '730', '300')],
    # signs and light: 1 line, 2-4 cyan, 5-7 pink, 8-11 the energizer
    [c3(k) for k in ('000', '001', '047', '267', '677', '614', '737', '767', '520', '740', '764', '777', '777', '777', '777', '777')],
    # the stork: 1 line, 2-5 white, 6-7 orange, 8-9 black, 10-12 the bundle, 13-15 heart
    [c3(k) for k in ('000', '112', '334', '556', '667', '777', '630', '750', '001', '223', '246', '467', '677', '400', '700', '755')],
]
N = 16
FINE = 8


def grid():
    s = (np.arange(N * FINE) + .5) / FINE
    return np.meshgrid(s, s)


def coarse(label, first=()):
    """The label that most of a pixel has. Labels in `first` win with less."""
    out = np.zeros((N, N), int)
    for y in range(N):
        for x in range(N):
            part = label[y * FINE:(y + 1) * FINE, x * FINE:(x + 1) * FINE]
            n = np.bincount(part.ravel(), minlength=16)
            for k in first:
                if n[k] > FINE * FINE * .35:
                    out[y, x] = k
                    break
            else:
                out[y, x] = n.argmax()
    return out


def ball(cx, cy, r, mouth, way):
    """A round body in the light from the top left. mouth: half its angle. way: 0 right, 1 up, 2 down."""
    X, Y = grid()
    dx, dy = X - cx, Y - cy
    d = np.hypot(dx, dy)
    a = {0: np.arctan2(dy, dx), 1: np.arctan2(dx, -dy), 2: np.arctan2(dx, dy)}[way]
    inside = d < r
    if mouth:
        along = {0: dx, 1: -dy, 2: dy}[way]
        inside &= ~((np.abs(a) < math.radians(mouth)) & (along > -.2))
    light = (-dx * .6 - dy * .8) / r
    label = np.where(inside, np.where(light > .42, 5, np.where(light > -.25, 4, np.where(light > -.68, 3, 2))), 0)
    return coarse(label)


def put(a, x, y, text, key):
    for j, line in enumerate(text):
        for i, k in enumerate(line):
            if k != '.' and 0 <= y + j < N and 0 <= x + i < N:
                a[y + j, x + i] = key[k]


KEY = {'k': 1, 'r': 10, 'R': 9, 'p': 11, 'w': 7, 'e': 8, 'b': 13, 'B': 12, 'c': 14, 'y': 4, 'Y': 5, 'd': 3, 'x': 0, 'g': 6}


def lady():
    """Right, up and down, each with the mouth closed, half open and open."""
    out = []
    for n, mouth in enumerate((0, 32, 58)):         # right. The bow is at the back of her head
        a = ball(7.6, 9, 6.6, mouth, 0)
        put(a, 1, 0, ('.rr..rr.', 'rrpRprrr', 'rrrRRrrr', '.rR..Rr.'), KEY)
        put(a, 8, 4, (('.ke', 'cww', 'cek') if n else ('.kk', 'cwe', 'cee')), KEY)
        if n == 0:
            put(a, 11, 8, ('..r', 'rrR', '..r'), KEY)
            put(a, 9, 11, ('k',), KEY)
        elif n == 1:
            put(a, 11, 6, ('.r', 'rr'), KEY)
            put(a, 11, 10, ('rr', '.r'), KEY)
            put(a, 8, 12, ('k',), KEY)
        else:
            put(a, 9, 4, ('.r', 'rr', 'r.')[:0], KEY)
            put(a, 10, 3, ('.r.', 'rr.'), KEY)
            put(a, 10, 13, ('rr.', '.r.'), KEY)
            put(a, 6, 13, ('k',), KEY)
        out.append(a)
    for n, mouth in enumerate((0, 32, 58)):         # up. The bow is at the left, below
        a = ball(8, 7.6, 6.6, mouth, 1)
        put(a, 0, 8, ('.rr.', 'rrrr', 'rpRr', '.RR.', 'rpRr', 'rrrr', '.rr.'), KEY)
        put(a, 4, 5, ('ccw', 'kwe'), KEY)
        if n == 0:
            put(a, 7, 1, ('rRr', '.r.', '.r.'), KEY)
        elif n == 1:
            put(a, 4, 2, ('.rr', '..r'), KEY)
            put(a, 10, 2, ('rr.', 'r..'), KEY)
        else:
            put(a, 1, 4, ('.rr', '..r')[:1], KEY)
            put(a, 12, 4, ('rr.',), KEY)
        out.append(a)
    for n, mouth in enumerate((0, 32, 58)):         # down
        a = ball(8, 8.6, 6.4, mouth, 2)
        put(a, 0, 1, ('.rr.', 'rrrr', 'rpRr', '.RR.', 'rpRr', 'rrrr', '.rr.'), KEY)
        put(a, 5, 8, ('kwe', 'ccw'), KEY)
        if n == 0:
            put(a, 7, 12, ('.r.', '.r.', 'rRr'), KEY)
        elif n == 1:
            put(a, 4, 12, ('..r', '.rr'), KEY)
            put(a, 10, 12, ('r..', 'rr.'), KEY)
        else:
            put(a, 2, 11, ('rr',), KEY)
            put(a, 12, 11, ('rr',), KEY)
        out.append(a)
    return out


def pacman():
    out = []
    for way in range(3):
        for mouth in (0, 32, 58):
            a = ball(8, 8, 6.8, mouth, way)
            if way == 0:
                put(a, 8, 3, ('ee', 'ee'), KEY)
            elif way == 1:
                put(a, 3, 6, ('ee', 'ee'), KEY)
            else:
                put(a, 3, 8, ('ee', 'ee'), KEY)
            out.append(a)
    return out


LOOKS = [(1, 0), (-1, 0), (0, -1), (0, 1)]          # right, left, up, down


def ghosts():
    """The body with 2 waves of its hem, for each look. Then the eyes alone, then scared with 2 waves."""
    X, Y = grid()

    def body(wave):
        cx, r = 8, 6.9
        inside = np.where(Y < 8, np.hypot(X - cx, (Y - 8) * 1.02) < r, np.abs(X - cx) < r)
        phase = (X - (cx - r)) / (2 * r) * 3 + (.5 if wave else 0)
        hem = 13.1 + 1.9 * np.abs(np.sin(phase * math.pi)) ** .7
        inside &= Y < hem
        inside &= Y > .8
        light = (-(X - cx) * .75 - (np.minimum(Y, 9) - 8) * .6) / r
        label = np.where(inside, np.where(light > .62, 5, np.where(light > -.38, 4, 3)), 0)
        label = np.where(inside & (Y > 12.6), np.where(X < cx + 3, 3, 2), label)
        label = np.where(inside & (X - cx > r - 1.1) & (Y > 5), 2, label)
        return coarse(label)

    def eyes(a, look):
        lx, ly = LOOKS[look]
        for ex in (3, 9):
            x, y = ex + (lx > 0), 4 + ly
            put(a, x, y, ('.ww.', 'wwww', 'wwww', 'wwwh', '.wh.'), {'w': 7, 'h': 9})
            put(a, x + 1 + lx, y + (0 if ly < 0 else 3 if ly > 0 else 2), ('ee', 'ee'), KEY)

    out = []
    for wave in (0, 1):
        for look in range(4):
            a = body(wave)
            a[2, 5:7] = np.where(a[2, 5:7] > 0, 6, 0)
            a[3, 4] = 6
            eyes(a, look)
            out.append(a)
    for look in range(4):
        a = np.zeros((N, N), int)
        eyes(a, look)
        out.append(a)
    for wave in (0, 1):
        a = body(wave)
        a[2, 5:7] = 6
        a[3, 4] = 6
        put(a, 4, 6, ('mm..mm', 'mm..mm'), {'m': 7})
        put(a, 10, 6, ('mm', 'mm'), {'m': 7})
        a[6:8, 8:10] = a[5, 8]
        a[6:8, 10:12] = 7
        put(a, 3, 10, ('.mm..mm..', 'm..mm..mm'), {'m': 8})
        a[10, 12] = 8
        out.append(a)
    return out


F = {'k': 1, 'R': 2, 'r': 3, 'p': 4, 'G': 5, 'g': 6, 'l': 7, 'B': 8, 'b': 9, 'Y': 10, 'y': 11, 'v': 12, 'w': 13, 'o': 14, 'D': 15}


def fruits():
    art = ['''
............bb..
..........bbBb..
........bbB.B...
......bbB..B....
.....bB...B.....
..Rrrb....B.....
.RrprrR..Rrrr...
.rpwrrR.RrprrrR.
.rrrrrR.rpwrrrR.
.RrrrRD.rrrrrrR.
..RRRD..RrrrrRD.
.........RRRRD..
''', '''
.....gg.bb.gg...
....glggbbglgg..
....GggglgggG...
...RrGggggGrrR..
..RrrrrGGrrwrrR.
..rrwrrrrrrrrrr.
..rrrrrrwrrrrrR.
..Rrrwrrrrrwrrr.
...rrrrrrrrrrR..
...RrrrwrrrrrR..
....RrrrrrwrR...
.....RrrrrrR....
......RrrrD.....
.......RRD......
''', '''
.....BbbbbbbB...
...Bbvyyyyyyby..
..ByvvyoooooyyB.
..bvyoo...oooyb.
.Byyo.......oyB.
.byo..BbbbB..ob.
.byyoBbvyybBoyb.
.BbyyyvyooyyyyB.
..Bbyyyo..oyybB.
...BbbbB..BbbB..
....BBB....BB...
''', '''
.........b......
....gg..bB......
...glgGbB.......
...GGG.b..rrr...
..RrrrrBrrrrrR..
.Rrpprrrrrrrrr..
.rpwprrrrrrrrrR.
.rppprrrrrrrrrR.
.rrprrrrrrrrrrR.
.rrrrrrrrrrrrRR.
.Rrrrrrrrrrrrr..
..rrrrrrrrrrRD..
..Rrrrrrrrrrr...
...RrrrrrrrRD...
....RRrDRRDD....
''', '''
........bb......
.......bB.......
.......B.gg.....
......lgGlgG....
.....lvlg.G.....
.....lvlggG.....
.....llllgG.....
....llvlllgG....
...llvlllllgG...
..llvvlllllggG..
..llvllllllggG..
..lllllllllggG..
..glllllllggGG..
...ggllllggGG...
.....gggGGG.....
''', '''
............BB..
...........Byb..
...........yyB..
..........yvyB..
.........Yyvy...
........YyvyY...
.......YyvyyY...
......YyvyyY....
.....YyvyyyY....
..B.YyvyyyY.....
..ByyvyyyY......
..Byyyyyy.......
...YyyyYY.......
....YYY.........
''']
    out = []
    for text in art:
        a = pixels(text, dict(F, **{'.': 0})).astype(int)
        b = np.zeros((N, N), int)
        top = (N - a.shape[0]) // 2
        b[top:top + a.shape[0], :a.shape[1]] = a[:, :N]
        out.append(b)
    return out


def peach():
    """The original's third fruit: a round one."""
    X, Y = grid()
    d = np.hypot(X - 7.8, Y - 8.8)
    light = (-(X - 7.8) * .6 - (Y - 8.8) * .8) / 6
    a = coarse(np.where(d < 6, np.where(light > .45, 12, np.where(light > -.35, 14, np.where(light > -.7, 9, 8))), 0))
    put(a, 7, 0, ('.Bgl', 'Bglg', 'B...'), F)
    put(a, 8, 4, ('b', 'b', 'b', 'b.'), F)
    return a


def energizers():
    X, Y = grid()
    out = []
    for r in (5.3, 4.8, 4.2):
        d = np.hypot(X - 8, Y - 8)
        shine = np.hypot(X - 8 + r * .3, Y - 8 + r * .35) / r
        out.append(coarse(np.where(d < r, np.where(shine < .42, 11, np.where(shine < .85, 10, np.where(shine < 1.15, 9, 8))), 0)))
    return out


S = {'k': 1, 'D': 2, 'd': 3, 'w': 4, 'W': 5, 'O': 6, 'o': 7, 'n': 8, 'N': 9, 'B': 10, 'b': 11, 'c': 12, 'H': 13, 'h': 14, 'p': 15}


def stage():
    """The stork flies to the left, 2 pictures of 32x16, with its beak first. Then the bundle, junior, a heart."""
    up = pixels('''
................NN..............
................nNNN............
.................wNNN...........
.................WwNNN..........
.................WWwNNNN........
..WWWW...........WWWwNNN........
.WWWnWW.........WWWWwNN.........
oWWWWWWw......WWWWWWWw..........
OoooWWWWWWWWWWWWWWWWWWWWWwwNN...
..OOo.dWWWWWWWWWWWWWWWWWWWwwNNN.
.......ddWWWWWWWWWWWWWWWwwwdNN..
..........dddWWWWWWWwwwddOo.....
..............dddddd...OOoo.....
.........................OOooo..
............................OOo.
................................
''', dict(S, **{'.': 0}))
    down = pixels('''
................................
................................
................................
................................
................................
..WWWW..........................
.WWWnWW.........................
oWWWWWWw......WWWWWWWWw.........
OoooWWWWWWWWWWWWWWWWWWWWWwwNN...
..OOo.dWWWWWWwwwwwwwWWWWWWwwNNN.
.......ddWWWWWWWWWWWwwWWwwwdNN..
..........dddWWWWWWWWNwdOo......
..............dWWWWwNN.OOoo.....
...............wwwNNN....OOooo..
...............wNNNN........OOo.
................NN..............
''', dict(S, **{'.': 0}))
    out = [up[:, :16], up[:, 16:], down[:, :16], down[:, 16:]]
    bundle = pixels('''
......kk........
.....ckBk.......
......bb........
.....cbbB.......
....ccbbbB......
...ccbcbbbB.....
..ccbbcbbbbB....
..cbbbbbbbbB....
..cbbbbbbbbB....
..BbbbbbbbBB....
...BbbbbbBB.....
.....BBBB.......
''', dict(S, **{'.': 0}))
    out.append(np.pad(bundle, ((2, 2), (2, 0)))[:, :16])
    heart = pixels('''
................
..hhhh....hhhh..
.hhpphh..hhhhhh.
hhpphhhhhhhhhhhH
hppphhhhhhhhhhhH
hpphhhhhhhhhhhhH
hhphhhhhhhhhhhHH
hhhhhhhhhhhhhhHH
.hhhhhhhhhhhhHH.
..hhhhhhhhhhHH..
...hhhhhhhhHH...
....hhhhhhHH....
.....hhhhHH.....
......hhHH......
.......HH.......
................
''', dict(S, **{'.': 0}))
    out.append(heart)
    return [a.astype(int) for a in out]


def junior():
    out = []
    for mouth in (0, 40):
        a = ball(8, 10.4, 4.6, mouth, 0)
        put(a, 8, 7, ('ee',), KEY)
        put(a, 5, 3, ('bbbb.', 'cbbbB', 'BBBBBBB'), KEY)       # a small cap
        out.append(a)
    return out


# name, group of colours, pictures. The first pattern of each has its name in src/art.h.
def everything():
    g = ghosts()
    fr = fruits()
    fr = fr[:2] + [peach()] + fr[2:]
    return [('lady', 0, lady()), ('pacman', 0, pacman()), ('ghost', 1, g[:8]), ('eyes', 1, g[8:12]), ('scared', 5, g[12:]),
            ('fruit', 7, fr), ('power', 8, energizers()), ('stork', 9, stage()), ('junior', 0, junior())]


def pack(a):
    a = np.asarray(a, np.uint8)
    return bytes((a[:, 0::2] << 4 | a[:, 1::2]).ravel())


if __name__ == '__main__':
    pics = []
    for name, group, p in everything():
        for k, a in enumerate(p):
            pics.append((a, GROUPS[group + (k % 4 if name == 'ghost' else 0)], 0))
    sheet(sys.argv[1], pics, 7, 9)
