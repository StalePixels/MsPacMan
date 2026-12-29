"""Packs our own art in data/art.bin, which the build puts behind the program, and
writes src/art.h.

    python3 tools/art/build.py

Pages of 8K: 0 to 2 the walls (80 pictures in a page, columns first), 3 the sprites,
4 the palettes and the tables, 5 the clapperboard, then the packed scenes, one zx7
stream for each 8K of Layer 2. zx7 runs in z88dk's Docker image.
"""
import os
import struct
import subprocess
import tempfile

import numpy as np

import scenes
import sprites
import tiles
from kit import ROOT, nxp

PAGE = 8192


def paged(blocks, per):
    out = b''
    for k in range(0, len(blocks), per):
        out += b''.join(blocks[k:k + per]).ljust(PAGE, b'\0')
    return out


def packed(pictures):
    with tempfile.TemporaryDirectory(dir=os.path.join(ROOT, 'build')) as tmp:
        for n, a in enumerate(pictures):
            columns = a.T.tobytes()
            for k in range(10):
                open(os.path.join(tmp, f'{n}-{k}'), 'wb').write(columns[k * PAGE:(k + 1) * PAGE])
        subprocess.run(['docker', 'run', '--rm', '-v', f'{tmp}:/w', '-w', '/w', os.environ.get('Z88DK_IMAGE', 'z88dk/z88dk:latest'),
                        'sh', '-c', 'ls | xargs -P 6 -n 1 z88dk-zx7 -f > /dev/null'], check=True)
        return [[open(os.path.join(tmp, f'{n}-{k}.zx7'), 'rb').read() for k in range(10)] for n in range(len(pictures))]


def main():
    os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
    lines = []
    walls = [t.T.tobytes() for t in tiles.every_tile()]
    out = paged(walls, 80)
    lines += [f'#define WALL_KINDS {len(tiles.KINDS)}']

    at, cells = 0, []
    for name, group, pics in sprites.everything():
        lines += [f'#define SP_{name.upper()} {at}', f'#define GROUP_{name.upper()} {group}']
        cells += [sprites.pack(a) for a in pics]
        at += len(pics)
    lines += [f'#define SPRITES_DRAWN {at}         /* then room for the signs */']
    assert at <= 64
    out += b''.join(cells).ljust(PAGE, b'\0')

    title, stage = scenes.title(), scenes.stage()
    lines += [f'#define TITLE_BOARD {title.board}']
    tables = b''
    for k in range(4):
        p = scenes.INKS + tiles.colours(k)
        p += [(0, 0, 0)] * (scenes.BULBS - len(p))
        tables += nxp(p + [(0, 0, 0)] * (256 - len(p)))
    tables += nxp(title.palette()) + nxp(stage.palette())
    groups = [c for g in sprites.GROUPS for c in g]
    tables += nxp(groups + [(0, 0, 0)] * (256 - len(groups)))
    lines += ['#define ART_PALETTES 0              /* 4 mazes, the title, the stage, the sprites */',
              f'#define ART_KINDS {len(tables)}']
    tables += bytes(tiles.KIND_OF)
    out += tables.ljust(PAGE, b'\0')

    boards = scenes.clapper()
    h, w = boards[0].shape
    lines += [f'#define CLAPPER_W {w}', f'#define CLAPPER_H {h}']
    out += b''.join(a.T.tobytes() for a in boards).ljust(PAGE, b'\0')

    lines += ['#define ART_SCENES 6                 /* the page of the lengths, 2 scenes of 10 words, then the streams */']
    streams = packed([title.a, stage.a])
    out += b''.join(struct.pack('<H', len(s)) for scene in streams for s in scene) + b''.join(s for scene in streams for s in scene)
    pages = (len(out) + PAGE - 1) // PAGE
    lines += [f'#define ART_PAGES {pages}', f'#define ART_SIZE {len(out)}UL', f'#define ART_STREAM {max(len(s) for scene in streams for s in scene)}    /* the longest */']
    os.makedirs(os.path.join(ROOT, 'data'), exist_ok=True)
    open(os.path.join(ROOT, 'data', 'art.bin'), 'wb').write(out)
    with open(os.path.join(ROOT, 'src', 'art.h'), 'w') as f:
        f.write('/* Written by tools/art/build.py: what is in data/art.bin. */\n#ifndef ART_H\n#define ART_H\n\n'
                + '\n'.join(lines) + '\n\n#endif\n')
    print(len(out), 'bytes,', pages, 'pages,', at, 'sprites')


main()
