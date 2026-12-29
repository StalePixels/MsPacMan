#!/usr/bin/env python3
"""The rules on the Next beside the rules on this computer, and the speed.

    python3 test/next/lockstep.py [-d] [-60] SEED [SECONDS]

The probe gives the program random keys and logs its state at each pass. The same keys
and the same seeds then go through the rules here, which test/rules/run.py compares with
the original. It also counts the passes in a second, and the frames with no new picture.
"""
import ctypes
import os
import random
import sys

import machine
sys.path.insert(0, os.path.join(machine.ROOT, 'test', 'speccy'))
from speccy import Original, rules_library  # noqa: E402

RUNS = 14               # as in src/main.c


def main():
    numbers = [int(a) for a in sys.argv[1:] if a.isdigit()]
    seed, seconds = numbers[0] if numbers else 1, numbers[1] if len(numbers) > 1 else 40
    rng = random.Random(seed)
    keys, k = bytearray(), 0
    for _ in range(40000):
        if rng.random() < .1:
            k = rng.choice((1, 2, 4, 8))
        keys.append(k)
    name = f'lockstep-{seed}' + ('-60' if '-60' in sys.argv else '')
    os.makedirs(machine.WORK, exist_ok=True)
    keyfile, log = (os.path.join(machine.WORK, name + x) for x in ('.keys', '.log'))
    open(keyfile, 'wb').write(keys)
    folder, code = machine.run(name, machine.START + seconds, [(machine.START + 1, 's')], [], dict(
        PAC_LOG=log, PAC_KEYS=keyfile, PAC_60='1' if '-60' in sys.argv else ''))

    o = Original()
    c = rules_library()
    ctypes.memmove((ctypes.c_uint8 * 65536).in_dll(c, 'mem'), o.mem, 65536)
    ctypes.c_uint8.in_dll(c, 'lfsr').value = 1
    set_seed = ctypes.c_uint16.in_dll(c, 'seed')
    room = (ctypes.c_uint8 * 200)()
    c.rules_work.restype = ctypes.c_uint16
    c.rules_lost.restype = ctypes.c_uint8

    here = lambda: bytes(room[:c.state_out(room)]).hex()
    same = games = 0
    pending = None                      # what the last pass found
    frames, stamps, last_pictures, no_picture = 0, [], None, 0
    waiting_go = busy = moved = False
    playing = 0
    for line in open(log):
        t = line.split()
        if t[0] == 'NEW':
            c.rules_new(int(t[1]))
            games += 1
            pending, waiting_go, busy = 'first', False, 0
            continue
        if t[0] == 'T':
            stamps.append(float(t[1]))
            pictures = int(t[2])
            if moved and last_pictures is not None:
                playing += 1
                no_picture += pictures == last_pictures
            moved = False
            last_pictures = pictures
            frames += 1
            continue
        if not games:
            continue
        # the state before this pass is that after the one before it
        if waiting_go:
            c.rules_go()
            waiting_go = False
        if here() != ''.join(t[4:6]):
            a, b = here(), ''.join(t[4:6])
            sys.exit(f'pass {t[1]} of game {games}: byte {next(i for i in range(0, len(a), 2) if a[i:i + 2] != b[i:i + 2]) // 2} is not the same\n{a}\n{b}')
        same += 1
        moved = True
        set_seed.value = int(t[3], 16)
        first = pending in ('first', 'again')
        # the keys of a pass are those that the probe has for it
        c.rules_pass(keys[int(t[1])])
        if first:
            waiting_go = True
            pending = None
            continue
        if busy:
            busy -= 1
            continue
        e = c.rules_work(RUNS)
        if e & 1:
            busy = 1
        if e & 0x40:
            c.rules_next()
            pending = 'again'
        elif e & 0x20:
            r = c.rules_lost(0)
            if r & 4:
                break
            pending = 'again'
    span = stamps[-1] - stamps[0]
    print(f'{name}: the same in {same} passes of {games} games; {frames / span:.2f} frames a second, '
          f'{no_picture} of {playing} frames of play with no new picture')


main()
