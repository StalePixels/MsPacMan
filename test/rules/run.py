"""Plays the original and the new rules side by side, with the same keys and the same
random numbers, and compares everybody and everything after each run of the main loop.

    python3 test/rules/run.py SEED [PASSES] [two] [level=N] [demo] [hunt] [alone]

hunt: the player looks for dots, and gets the lost lives back. alone: no ghosts.
"""
import ctypes, os, random, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'speccy'))
from speccy import Original, rules_library

NEVER = 1 << 62
LONG = 69888 * 5000
WORDS = [a for a in sys.argv[1:] if not a.isdigit()]
NUMBERS = [int(a) for a in sys.argv[1:] if a.isdigit()]
SEED = NUMBERS[0] if NUMBERS else 1
PASSES = NUMBERS[1] if len(NUMBERS) > 1 else 20000
TWO, DEMO, HUNT, ALONE = (w in WORDS for w in ('two', 'demo', 'hunt', 'alone'))
LEVEL = next((int(w[6:]) for w in WORDS if w.startswith('level=')), 1)


class Who(ctypes.Structure):
    _fields_ = [(n, t) for n, t in (
        ('x', ctypes.c_uint8), ('y', ctypes.c_uint8), ('dx', ctypes.c_int8), ('dy', ctypes.c_int8),
        ('period', ctypes.c_uint8), ('count', ctypes.c_uint8), ('going', ctypes.c_uint8), ('on', ctypes.c_uint8),
        ('flags', ctypes.c_uint8), ('shift', ctypes.c_uint8), ('shift_was', ctypes.c_uint8), ('row', ctypes.c_uint8),
        ('step', ctypes.c_uint8), ('wx', ctypes.c_int8), ('wy', ctypes.c_int8),
        ('x_was', ctypes.c_uint8), ('y_was', ctypes.c_uint8), ('base', ctypes.c_uint16), ('image', ctypes.c_uint16), ('image_was', ctypes.c_uint16))]


class Player(ctypes.Structure):
    _fields_ = [('score', ctypes.c_uint16), ('lives', ctypes.c_uint8), ('level', ctypes.c_uint8), ('dots', ctypes.c_uint8)]


AT = dict(x=0, y=1, dx=2, dy=3, period=4, count=13, going=5, on=6, flags=23, shift=24, row=12, step=28, wx=30, wy=31)
KEYS = {1: (5, 1), 2: (5, 0), 4: (2, 0), 8: (1, 0)}


STEPS = [(1, 0, -1), (2, 0, 1), (4, -1, 0), (8, 1, 0)]
random.Random(SEED).shuffle(STEPS)      # each seed looks another way first


def way_to_dot(field, colour, x, y, dx=0, dy=0, danger=()):
    """The key for the first step to the nearest dot, by cells."""
    free = lambda r, k: 1 <= r < 23 and all(colour[r * 32 + (q if q < 32 else q - 31)] & 0x40 for q in (k, k + 1))
    # She is 12 pixels wide, from the third of 16.
    dot = lambda r, k: any(field[r * 256 + 32 * i + (q if q < 32 else q - 31)] & m for q, m in ((k, 0x3F), (k + 1, 0xFC)) for i in (3, 4))
    # A key works from the next cell on: she takes the turn there.
    r, k = y >> 3, x >> 3
    q = k + dx
    q = 31 if q == 0 else 1 if q == 32 else q
    if (dx or dy) and free(r + dy, q):
        r, k = r + dy, q
    first = {(r, k): 0}
    ring = [(r, k)]
    while ring:
        r, k = at = ring.pop(0)
        if first[at] and dot(r, k):
            return first[at]
        for key, dr, dk in STEPS:
            q = k + dk
            q = 31 if q == 0 else 1 if q == 32 else q
            if any(abs(gx - q * 8) < 28 and abs(gy - (r + dr) * 8) < 20 and
                   abs(gx - q * 8) + abs(gy - (r + dr) * 8) < abs(gx - k * 8) + abs(gy - r * 8) for gx, gy in danger):
                continue
            if free(r + dr, q) and (r + dr, q) not in first:
                first[r + dr, q] = first[at] or key
                ring.append((r + dr, q))
    return 0


def main():
    o = Original()
    c = rules_library()
    c.rules_work.restype = ctypes.c_uint16
    u8 = lambda n: ctypes.c_uint8.in_dll(c, n).value
    u16 = lambda n: ctypes.c_uint16.in_dll(c, n).value
    who = (Who * 6).in_dll(c, 'who')
    players = (Player * 2).in_dll(c, 'players')
    ctypes.memmove((ctypes.c_uint8 * 65536).in_dll(c, 'mem'), o.mem, 65536)
    chance = (ctypes.c_uint8 * (1 << 20)).in_dll(c, 'chance')
    rng = random.Random(SEED)
    for i in range(1 << 20):
        o.rnd[i] = chance[i] = rng.randrange(128)

    # the original: its title, then the start
    o.next_int = o.t + o_frame
    if DEMO:
        o.to(0xE06F, limit=NEVER)
    else:
        o.run(3500000 * 3)
        if TWO:
            o.key(2, 4); o.run(3500000); o.key(2, 4, 0)
        o.key(1, 1); o.to(0xC1FF); o.key(1, 1, 0)
    for level in ([10] if LEVEL > 10 else []) + ([LEVEL] if LEVEL > 1 else []):
        if not o.to(0xC290, limit=LONG):
            sys.exit('the original is lost at %04X' % o.pc)
        o.mem[0xB3E4] = level - 1
        o.mem[0xB3F8] = 0
        o.sp -= 0
        o.pc = 0xCEE4
        o.sp -= 2                               # what the call to the work of a dot leaves
        o.next_int = o.t + o_frame
    if not o.to(0xC290, limit=LONG):
        sys.exit('the original is lost at %04X' % o.pc)
    o.next_int = NEVER
    c.rules_new(int(DEMO))
    if LEVEL > 1:
        players[0].level = LEVEL - 1
        c.blink_set((o.mem[0xB3E8] - 1) % 24)
        c.runs_set(o.mem[0xCD54])
        c.rules_next()
    c.rules_pass(0); c.siren_pass(); c.rules_go()
    if 1:
        for p in (0, 1):
            players[p].lives = o.mem[0xB3CE + p]
    ctypes.c_uint32.in_dll(c, 'chance_n').value = o.rnd_n

    def compare(when):
        bad = []
        for n in range(6):
            at = 0xB300 + 32 * n
            if not o.mem[at + 6] and not who[n].on:
                continue
            for f, off in AT.items():
                ours = getattr(who[n], f) & 255
                theirs = o.mem[at + off]
                if f == 'flags':
                    ours &= 0xCF; theirs &= 0xCF
                if f == 'on':
                    ours, theirs = bool(ours), bool(theirs)
                if ours != theirs:
                    bad.append(f'{n}.{f} {ours:02x} not {theirs:02x}')
        if c.blink_count() != o.mem[0xB3E8]:
            bad.append(f'blink {c.blink_count()} not {o.mem[0xB3E8]}')
        if c.runs_count() != o.mem[0xCD54]:
            bad.append(f'runs {c.runs_count()} not {o.mem[0xCD54]}')
        for n in range(1, 6):
            if who[n].image != o.word(0xB307 + 32 * n):
                bad.append(f'{n}.image {who[n].image:04x} not {o.word(0xB307 + 32 * n):04x}')
        for name, at, size in (('passes', 0x5C78, 2), ('mode', 0xB3FA, 1), ('power_left_at', 0xB3FB, 2), ('power_time', 0xB3EF, 2),
                               ('caught', 0xB3E1, 1), ('high_score', 0xB3F5, 2), ('door_colour', 0xB3E0, 1),
                               ('dot_colour', 0xB3EB, 1), ('power_colour', 0xB3EC, 1), ('dots_all', 0xC5D7, 1)):
            ours = u16(name) if size == 2 else u8(name)
            theirs = o.word(at) if size == 2 else o.mem[at]
            if ours != theirs and (name != 'power_left_at' or u8('mode') & 0x10):
                bad.append(f'{name} {ours:x} not {theirs:x}')
        for p in (0, 1):
            for name, at in (('lives', 0xB3CE), ('level', 0xB3E4), ('dots', 0xB3F8)):
                if getattr(players[p], name) != o.mem[at + p]:
                    bad.append(f'player {p} {name} {getattr(players[p], name)} not {o.mem[at + p]}')
            if players[p].score != o.word(0xB3F1 + 2 * p):
                bad.append(f'player {p} score {players[p].score} not {o.word(0xB3F1 + 2 * p)}')
        # Bit 4, a sprite near her, comes and goes a little apart. What it does shows elsewhere.
        if (u8('touched') & 0x0C) != (o.mem[0xB3EA] & 0x0C):
            bad.append(f'touched {u8("touched"):02x} not {o.mem[0xB3EA]:02x}')
        if ctypes.c_uint32.in_dll(c, 'chance_n').value != o.rnd_n:
            bad.append('another count of random numbers, at %04X' % o.rnd_pc[o.rnd_n - 1])
        if bad:
            sys.exit(f'seed {SEED}, {when}: ' + '; '.join(bad))

    seen = {}
    field = (ctypes.c_uint8 * 5888).in_dll(c, 'field')
    colour = (ctypes.c_uint8 * 768).in_dll(c, 'colour')
    keys = roam = 0
    compare('start')
    for n in range(PASSES):
        if HUNT:
            if n < roam:
                pass
            elif rng.random() < .004:           # or it goes to and fro for ever
                roam, keys = n + 30, rng.choice((1, 2, 4, 8))
            elif not (who[5].x | who[5].y) & 7:
                keys = way_to_dot(field, colour, who[5].x, who[5].y, who[5].dx, who[5].dy,
                                  [(g.x, g.y) for g in who[1:5] if not g.flags & 7])
            for p in (0, 1):
                if players[p].lives == 1:
                    players[p].lives = o.mem[0xB3CE + p] = 5
        elif rng.random() < .12:
            keys = rng.choice((1, 2, 4, 8, 1, 2, 4, 8, 5, 10, 0))
        if ALONE:
            for g in range(1, 5):
                who[g].on = o.mem[0xB306 + 32 * g] = 0
        for bit, k in KEYS.items():
            o.key(*k, 1 if keys & bit else 0)
        edges = o.edge_n
        o.iff = 1
        o.next_int = o.t                        # one interrupt, then none
        o.to(0xC290)
        o.next_int = NEVER
        c.rules_pass(keys); c.siren_pass()
        toggles = 2 * u8('tone_cycles')
        if o.edge_n - edges not in (toggles, toggles - 1):
            sys.exit(f'seed {SEED}, pass {n}: tone of {toggles} changes, not {o.edge_n - edges}')
        if toggles > 3:
            half = o.edges[edges + 2] - o.edges[edges + 1]
            if not 0 <= half - 26 * u8("tone_period") < 90:
                sys.exit(f'seed {SEED}, pass {n}: period {u8("tone_period")}, not {half / 26}')
        compare(f'pass {n}')
        for k in range(rng.choice((1, 2, 9, 14, 15))):
            e = c.rules_work(1)
            for bit, name in enumerate(('dot', 'power', 'ghost', 'fruit', 'extra', 'death', 'maze')):
                if e >> bit & 1:
                    seen[name] = seen.get(name, 0) + 1
            if e & 0x60:
                o.next_int = o.t + 4 * o_frame       # after the sound of a dot
                if not o.to(0xC290, 0xDCE5, 0xDE1D, limit=LONG):
                    sys.exit('the original is lost at %04X' % o.pc)
                over = o.pc != 0xC290
                o.next_int = NEVER
                if e & 0x40:
                    c.rules_next()
                else:
                    r = c.rules_lost(int(TWO))
                    if bool(r & 4) != over:
                        sys.exit(f'seed {SEED}, pass {n}: over {r} not {over}')
                    if over:
                        print(f'seed {SEED}: the same for {n} passes, to the end of the game: {seen}, level {players[0].level}, score {players[0].score}0')
                        return
                c.rules_pass(keys); c.siren_pass(); c.rules_go()
                compare(f'pass {n}, after event {e:x}')
                break
            o.to(0xC290)
            compare(f'pass {n} run {k}')
    print(f'seed {SEED}: the same for {PASSES} passes: {seen}, level {players[0].level}, score {players[0].score}0')


o_frame = 69888
main()
