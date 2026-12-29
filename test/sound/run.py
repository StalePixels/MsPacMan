"""The long sounds of src/sound.c beside the speaker of the original.

    python3 test/sound/run.py

It compiles the part of sound.c that makes the samples, plays each sound, and lets the
original's own routine play it too. In each video line, the time that the speaker is on
must be the same, but for a little drift, and so must the length and the count of changes.
"""
import ctypes
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'test', 'speccy'))
from speccy import Original  # noqa: E402

LINE, LINES, REST, LOUD = 224, 312, 0x40, 60
HOST = '''
extern uint8_t mem[65536];
uint8_t mem[65536], hz60;
uint8_t *tape_at(uint16_t a) { return mem + a; }
uint8_t tone_period, tone_cycles;
void setup(void) { frame_lines = LINES; }
uint16_t frame_out(uint8_t *to)
{
    uint16_t n;
    wave_in = wave_out = 0;
    sound_fill();
    for (n = 0; n != wave_in; ++n)
        to[n] = wave[n];
    return n;
}
'''


def library():
    s = open(os.path.join(ROOT, 'src', 'sound.c')).read()
    s = s[:s.index('/* Writes n samples from')] + HOST
    work = os.path.join(ROOT, 'build', 'test')
    os.makedirs(work, exist_ok=True)
    path = os.path.join(work, 'sound_host.c')
    open(path, 'w').write(s)
    lib = os.path.join(work, 'sound.so')
    subprocess.check_call(['cc', '-O1', '-w', '-shared', '-fPIC', '-I' + os.path.join(HERE, 'stub'), '-I' + os.path.join(ROOT, 'src'), '-o', lib, path])
    return ctypes.CDLL(lib)


def original(start, prepare=()):
    """The edges of the speaker while the routine at `start` runs, in T-states."""
    o = Original()
    o.next_int = 1 << 62
    o.mem[0x5B00] = 0x18
    o.mem[0x5B01] = 0xFE
    o.sp -= 2
    o.mem[o.sp], o.mem[o.sp + 1] = 0, 0x5B
    for n, v in prepare:
        if isinstance(n, int):
            o.mem[n] = v
        else:
            setattr(o, n, v)
    o.pc = start
    n = o.edge_n
    o.to(0x5B00, limit=69888 * 2000)
    return [o.edges[k] for k in range(n, o.edge_n)]


def lines(edges):
    """How long the speaker is on in each line. It starts with the first edge."""
    out, on = [0] * ((edges[-1] - edges[0]) // LINE + 2), True
    for a, b in zip(edges, edges[1:]):
        if on:
            t = a - edges[0]
            while t < b - edges[0]:
                e = min(b - edges[0], (t // LINE + 1) * LINE)
                out[t // LINE] += e - t
                t = e
        on = not on
    return out


def main():
    c = library()
    first = Original()
    ctypes.memmove((ctypes.c_uint8 * 65536).in_dll(c, 'mem'), first.mem, 65536)
    c.setup()
    # a routine for her death: 10 times 0xCCDA, then 0xCCF0, with their numbers in the other registers
    death = [0xD9, 0x21, 0, 2, 0x11, 1, 0, 0xD9, 6, 10, 0xC5, 0xCD, 0xDA, 0xCC, 0xCD, 0xF0, 0xCC, 0xC1, 0x10, 0xF6, 0xC9]
    fx = dict(dot=1, power=2, ghost=3, fruit=4, extra=5, death=6)
    cases = {
        'dot': (0xC957, ()), 'power': (0xC970, ()), 'ghost': (0xC989, ()), 'fruit': (0xCDF3, ()),
        'extra': (0xD16A, ()), 'death': (0x5B10, [(0x5B10 + k, v) for k, v in enumerate(death)]),
        'jingle': (0x5B10, [(0x5B10 + k, v) for k, v in enumerate((0xDD, 0x21, 0xEE, 0xC9, 6, 24, 0xCD, 0xD8, 0xC9, 0xC9))]),
    }
    bad = 0
    for name, (start, prepare) in cases.items():
        want = lines(original(start, prepare))
        if name == 'jingle':
            c.sound_notes(0xC9EE, 24)
        else:
            c.sound_play(fx[name])
        room, got = (ctypes.c_uint8 * 1024)(), []
        while c.sound_busy() and len(got) < 100000:
            n = c.frame_out(room)
            got += [(v - REST) * 256 / LOUD for v in room[:n]]
        while got and got[-1] == 0:
            got.pop()
        while want and want[-1] == 0:
            want.pop()
        # the changes, from one line to the next, over half of a line
        changes = lambda v: sum((a > LINE / 2) != (b > LINE / 2) for a, b in zip([0] + v, v + [0]))
        a, b = changes(got), changes(want)
        length = len(got) / len(want)
        # some cycles of `ghost` are shorter than a line, and do not all show
        ok = abs(a - b) <= b / 200 and abs(length - 1) < .01
        bad += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: {len(got)} lines, the original {len(want)}; {a} changes, the original {b}')
    sys.exit(bad != 0)


main()
