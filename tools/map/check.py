#!/usr/bin/env python3
"""Decodes every item of map.json from the original file, and checks the map.

    python3 tools/map/check.py

It writes the pictures to build/map/items/ and the texts to build/map/items/texts.txt. It
stops when an item is outside the file, when two items overlap, when a pointer leads to
something that is not an item, or when a list does not end where its item does. Then it
lists the bytes that are in no item.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'test', 'speccy'))
from speccy import png  # noqa: E402

DATA = open(os.path.join(ROOT, 'original', 'MSPACMAN.TAP'), 'rb').read()
ITEMS = json.load(open(os.path.join(HERE, 'map.json')))['items']
OUT = os.path.join(ROOT, 'build', 'map', 'items')
LETTERS = ' 0123456789>!:-()' + '^v><' + 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'
bad = []


def body(i):
    return b''.join(DATA[p['offset']:p['offset'] + p['length']] for p in i['pieces'])


BY = {i['id']: i for i in ITEMS}
START = {int(i['address'], 16): i for i in ITEMS if 'address' in i}
FONT = body(BY['text/font'])
LOGO = body(BY['title/logo-font'])


def grid(cells, wide, font=FONT):
    rows = len(cells) // wide
    on = [[font[8 * cells[y // 8 * wide + x // 8] + y % 8] >> (7 - x % 8) & 1 for x in range(wide * 8)] for y in range(rows * 8)]
    return on


def save(name, on, zoom=2):
    rgb = bytearray()
    for row in on:
        line = b''.join((b'\xff\xff\xff' if v else b'\0\0\x40') * zoom for v in row)
        rgb += line * zoom
    png(os.path.join(OUT, name.replace('/', '-') + '.png'), len(on[0]) * zoom, len(on) * zoom, rgb)


def text(b):
    return ''.join(LETTERS[c] if c < len(LETTERS) else '#' for c in b)


def characters(name, b, font=FONT):
    if max(b) * 8 + 8 > len(font):
        bad.append(f'{name}: character {max(b)} is not in the font')
        return False
    return True


def main():
    os.makedirs(OUT, exist_ok=True)
    at = 0
    spans = sorted((p['offset'], p['offset'] + p['length'], i['id']) for i in ITEMS for p in i['pieces'])
    free = []
    for a, b, name in spans:
        if b > len(DATA):
            bad.append(f'{name} is outside the file')
        if a < at:
            bad.append(f'{name} overlaps what is before it')
        if a > at:
            free.append((at, a))
        at = max(at, b)
    if at < len(DATA):
        free.append((at, len(DATA)))
    texts = []
    for i in ITEMS:
        name, kind, b = i['id'], i['kind'], body(i)
        if kind == 'screen':
            save(name, [[b[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1 for x in range(256)] for y in range(192)])
        elif kind == 'font':
            n = len(b) // 8
            save(name, grid(bytes(range(n)) + bytes(-n % 16), 16, b + bytes(8 * 16)))
        elif kind == 'cells':
            if characters(name, b):
                save(name, grid(b, 32))
        elif kind == 'colours':
            if len(b) != 768:
                bad.append(f'{name}: not 768 bytes')
        elif kind == 'shapes':
            w, n = i['columns'], i['count']
            on = []
            for k in range(n):
                p = b[k * w * 8:]
                on += [[p[(x // 8) * 8 + y] >> (7 - x % 8) & 1 for x in range(w * 8)] for y in range(8)] + [[0] * (w * 8)]
            save(name, on, 4)
        elif kind == 'records':
            for k in range(0, len(b), 32):
                base = b[k + 26] | b[k + 27] << 8
                if START.get(base, {}).get('kind') != 'shapes' and base != 0x98D8 and base != 0xAA98:
                    bad.append(f'{name}: the pictures at {base:04X} are not an item')
        elif kind in ('text', 'signs', 'logo', 'kiss', 'clapper'):
            font = LOGO if kind == 'logo' else FONT
            wide = {'text': len(b) - 1, 'signs': 2, 'logo': 32, 'clapper': 7}.get(kind)
            if kind == 'kiss':
                cells = b[2:4] + b[5:7]
                save(name + '-heart', grid(cells, 2), 4)
                cells, wide = b''.join(b[k:k + 4] for k in range(8, 33, 5)), 4
            else:
                if len(b) % (wide + 1):
                    bad.append(f'{name}: its length is not of whole rows')
                cells = b''.join(b[k:k + wide] for k in range(0, len(b), wide + 1))
            if characters(name, cells, font):
                save(name, grid(cells, wide, font), 4)
            if kind == 'text':
                texts.append(f'{name}: {text(cells)}')
        elif kind == 'notes':
            if len(b) % 2:
                bad.append(f'{name}: half a note')
            texts.append(f'{name}: ' + ' '.join(f'{b[k]}x{b[k + 1]}' for k in range(0, len(b), 2)))
        elif kind == 'vectors':
            if set(b) != {0xB5}:
                bad.append(f'{name}: not all the same')
    open(os.path.join(OUT, 'texts.txt'), 'w').write('\n'.join(texts) + '\n')
    for x in bad:
        print('error:', x)
    print(f'{len(ITEMS)} items, {len(DATA)} bytes')
    for a, b in free:
        print(f'in no item: {a} to {b - 1}, {b - a} bytes')
    sys.exit(1 if bad else 0)


main()
