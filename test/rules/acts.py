"""The intermissions beside the original, pass by pass.

    python3 test/rules/acts.py ACT
"""
import ctypes, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'speccy'))
from speccy import Original, rules_library

FRAME, LONG = 69888, 69888 * 5000


class Actor(ctypes.Structure):
    _fields_ = [('x', ctypes.c_uint8), ('y', ctypes.c_uint8), ('dx', ctypes.c_int8), ('dy', ctypes.c_int8)] + [
        (n, ctypes.c_uint8) for n in ('period', 'count', 'going', 'on', 'part')] + [('base', ctypes.c_uint16)]


def main():
    act = int(sys.argv[1])
    o = Original()
    c = rules_library()
    ctypes.memmove((ctypes.c_uint8 * 65536).in_dll(c, 'mem'), o.mem, 65536)
    actors = (Actor * 4).in_dll(c, 'actors')
    u16 = lambda n: ctypes.c_uint16.in_dll(c, n).value
    o.next_int = o.t + FRAME
    o.run(3500000 * 3)
    o.key(1, 1); o.to(0xC1FF); o.key(1, 1, 0)
    o.to(0xC290, limit=LONG)
    end = 0x5B00
    o.sp -= 2
    o.mem[o.sp], o.mem[o.sp + 1] = 0, 0x5B
    o.iff = 0
    o.pc = {1: 0xD387, 2: 0xD7E9, 3: 0xDA9D}[act]
    c.act_begin(act)
    n, notes, theirs = 0, 0, 0
    while o.to(0xB604, 0xC825, end, limit=LONG):
        if o.pc == end:
            break
        if o.pc == 0xC825:
            theirs += 1
            continue
        n += 1
        if not c.act_pass():
            print(f'act {act}: ours ends after {n - 1} passes')
            break
        if u16('act_note'):
            notes += 1
        for k in range(2 if act == 2 else 4):
            at = 0xB300 + 32 * k
            a = actors[k]
            got = [bool(a.on)] + ([a.x, a.y, a.dx & 255, a.dy & 255] if a.on else [])
            want = [bool(o.mem[at + 6])] + ([o.mem[at], o.mem[at + 1], o.mem[at + 2], o.mem[at + 3]] if o.mem[at + 6] else [])
            if got != want:
                sys.exit(f'act {act} pass {n} actor {k}: {got} not {want}')
    while o.pc != end and o.to(0xB604, 0xC825, end, limit=LONG) and o.pc != end:
        n += o.pc == 0xB604
        theirs += o.pc == 0xC825
    print(f'act {act}: the same, {n} passes, {notes} notes of {theirs}')


main()
