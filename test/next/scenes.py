#!/usr/bin/env python3
"""Plays scenes on the Next and makes a sheet of pictures of each, to look at.

    python3 test/next/scenes.py [-d] NAME ...      -d: the debug build

The sheets are build/test/scene-NAME.png. In `download` the original is not on the card,
so this one needs a network.
"""
import os
import sys

import machine

S = machine.START
PLAY = [(S + 1, 's')]
SCENES = {
    'start': (S + 5, [], [8, 8.6, 9.2, 10, 11, 12, 14, 16], '', {}),
    'play': (S + 14, PLAY, [S + 2, S + 4, S + 5.5, S + 6.5, S + 8, S + 10, S + 12, S + 13], '', {}),
    # an energizer, a ghost beside her, and then a fruit
    'power': (S + 18, PLAY + [(S + 7.2, 'q')], [S + 7 + k * .4 for k in range(1, 21)],
              f'{S + 7} who 115 16;{S + 7} who 116 32;{S + 7.05} who 117 0;{S + 8.6} who 92 16;{S + 8.6} who 93 16;{S + 11} passes 1 5;'
              f'{S + 11.6} who 0 16;{S + 11.6} who 1 16', {}),
    'over': (S + 22, PLAY, [S + 7 + k for k in range(1, 15)], f'{S + 6.6} players 2 1', {}),
    'demo': (S + 48, [], [S + 28 + k * 1.2 for k in range(1, 17)], '', {}),
    'two': (S + 34, [(S + .5, 't'), (S + 1.5, 's')], [S + 1] + [S + 11 + k * 1.5 for k in range(1, 16)], '', {}),
}


def place(t, n, x, y):
    return f'{t} who {23 * n} {x};{t} who {23 * n + 1} {y};'


# Moments for the pictures of the page: the title, blue ghosts in maze 1, and a chase in maze 3.
SCENES['shots'] = (S + 34, PLAY + [(S + 7.2, 'q'), (S + 7.5, 'p'), (S + 10, 'q'), (S + 12, 'o')], [S + .6, S + .9] + [S + 7.6 + k * .15 for k in range(8)] + [S + 10 + k * .8 for k in range(10)],
                   place(S + 7, 5, 16, 32) + f'{S + 7.05} who 117 0;' + place(S + 7.4, 4, 56, 16), {})


def level(n):
    """The last dots of the maze before level n: what comes after it."""
    return f'{S + 7} players 3 {n - 1};{S + 7} players 4 {[198, 222, 216, 212][0] - 2}'


for n, seconds in ((2, 12), (3, 26), (6, 37), (10, 27)):
    SCENES[f'level{n}'] = (S + 7 + seconds, PLAY, [S + 6 + k * seconds / 16 for k in range(1, 17)], level(n), {})

# Maze 3, when everyone is on the way.
SCENES['shots3'] = (S + 62, PLAY + [(S + 47, 'q'), (S + 50, 'p'), (S + 53, 'q'), (S + 55, 'o')], [S + 47 + k * .9 for k in range(16)], level(6), {})

for name in [a for a in sys.argv[1:] if not a.startswith('-')]:
    seconds, keys, snaps, pokes, env = SCENES[name] if name != 'download' else (30, [], [9, 10, 12, 15, 20, 25, 29], '', {})
    env = dict(env, PAC_POKES=pokes, PAC_PC=os.environ.get('PAC_PC', ''))
    folder, code = machine.run('scene-' + name, seconds, keys, snaps, env, tape=name != 'download', fast=name != 'download')
    out = os.path.join(machine.WORK, f'scene-{name}.png')
    machine.sheet(folder, out)
    print('ok   ' if code == 0 else 'FAIL ', name, out, folder)
