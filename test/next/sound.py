#!/usr/bin/env python3
"""Records what the Next plays at the start of a game, and measures the notes.

    python3 test/next/sound.py [-d]

The recording goes to a file, with no sound card. Each long note of the jingle must have
the pitch and the length of the original's, which come from its list in the tape.
"""
import math
import os
import struct
import sys
import wave

import machine

FRAME = 69888 / 3500000
FIRST = 7168 + 0xC9EE - 0x62C7


def main():
    cfg = os.path.join(machine.WORK, 'sound-cfg')
    os.makedirs(cfg, exist_ok=True)
    # The DACs rest at a level where the recording is cut off, so they are softer here.
    open(os.path.join(cfg, 'tbblue.cfg'), 'w').write('<?xml version="1.0"?>\n<mameconfig version="10"><system name="tbblue"><mixer>'
        + ''.join(f'<device_volume device=":dac{n}" gain="0.2" />' for n in range(4)) + '</mixer></system></mameconfig>\n')
    out = os.path.join(machine.WORK, 'sound.wav')
    folder, code = machine.run('sound', machine.START + 8, [(machine.START + 1, 's')], [], {}, lines=[f'mame -wavwrite {out} -cfg_directory {cfg}'])
    w = wave.open(out)
    rate, channels = w.getframerate(), w.getnchannels()
    raw = w.readframes(w.getnframes())
    v = [x[0] for x in struct.iter_unpack('<' + 'h' * channels, raw)]
    v = v[int((machine.START + .8) * rate):]
    tape = open(os.path.join(machine.ROOT, 'original', 'MSPACMAN.TAP'), 'rb').read()
    notes = [(tape[FIRST + 2 * k], tape[FIRST + 2 * k + 1]) for k in range(13)]

    def power(at, length, f):
        part = v[at:at + length]
        mean = sum(part) / max(1, len(part))
        a = sum((x - mean) * math.cos(2 * math.pi * f * n / rate) for n, x in enumerate(part))
        b = sum((x - mean) * math.sin(2 * math.pi * f * n / rate) for n, x in enumerate(part))
        return math.hypot(a, b) / max(1, length)

    times, t = [], 0
    for p, n in notes:
        times.append(t)
        t += n * (52 * p + 111) / 3500000
    pitch = [3500000 / (52 * p + 111) for p, n in notes]
    long = [k for k in range(13) if notes[k][1] > 50]
    # where the jingle starts: the place where its first long notes are strongest
    step = rate // 100
    size = int(.1 * rate)
    best = max(range(0, int(3.5 * rate), step), key=lambda s: sum(power(s + int((times[k] + .06) * rate), size // 4, pitch[k]) for k in long[:4]))
    bad = 0
    for k in long:
        length = notes[k][1] / pitch[k]
        at = best + int((times[k] + length * .2) * rate)
        n = int(length * .6 * rate)
        # a line of the Next is a little longer or shorter than the Spectrum's, by its video mode
        around = {c: max(power(at, n, pitch[k] * 2 ** ((c + d / 10) / 12)) for d in (-3, -2, -1, 0, 1)) for c in range(-4, 5)}
        top = max(around, key=around.get)
        good = top == 0 and around[0] > 100
        bad += not good
        print(f'{"ok  " if good else "FAIL"} note {k}: {pitch[k]:.0f} Hz, strongest {top:+d} half tones from it, level {around[0]:.0f}')
    sys.exit(bad != 0)


main()
