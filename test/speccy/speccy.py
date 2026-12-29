"""The original game in memory, run by z80.c.

    from speccy import Original
    o = Original('original/MSPACMAN.TAP')
"""
import ctypes, os, subprocess, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
TAPE = os.path.join(ROOT, 'original', 'MSPACMAN.TAP')

MAIN_OFFSET, MAIN_LENGTH, FIRST = 7168, 40249, 0x62C7   # where the game runs
SCREEN_OFFSET = 251
START = 0xDCDE


def shared(name, sources, flags=(), uses=()):
    """Compiles C to a shared library in build/test/ and loads it."""
    out = os.path.join(ROOT, 'build', 'test')
    os.makedirs(out, exist_ok=True)
    lib = os.path.join(out, name)
    if not os.path.exists(lib) or any(os.path.getmtime(x) > os.path.getmtime(lib) for x in (*sources, *uses)):
        new = '%s.%d' % (lib, os.getpid())      # tests run side by side
        subprocess.check_call(['cc', '-O2', '-Wall', '-Wno-overriding-option', '-shared', '-fPIC', '-o', new, *flags, *sources])
        os.replace(new, lib)
    return ctypes.CDLL(lib)


class Original:
    def __init__(self, tape=TAPE):
        self.z = z = shared('z80.so', [os.path.join(HERE, 'z80.c')])
        z.run.argtypes = [ctypes.c_uint64]
        self.mem = (ctypes.c_uint8 * 65536).in_dll(z, 'mem')
        self.keys = (ctypes.c_uint8 * 8).in_dll(z, 'keys')
        self.stops = (ctypes.c_uint8 * 65536).in_dll(z, 'stops')
        self.rnd = (ctypes.c_uint8 * (1 << 20)).in_dll(z, 'rnd')
        self.rnd_pc = (ctypes.c_uint16 * (1 << 20)).in_dll(z, 'rnd_pc')
        self.edges = (ctypes.c_uint64 * (1 << 20)).in_dll(z, 'edges')
        d = open(tape, 'rb').read()
        ctypes.memmove(ctypes.addressof(self.mem) + FIRST, d[MAIN_OFFSET:MAIN_OFFSET + MAIN_LENGTH], MAIN_LENGTH)
        ctypes.memmove(ctypes.addressof(self.mem) + 0x4000, d[SCREEN_OFFSET:SCREEN_OFFSET + 6912], 6912)
        for name in ('pc', 'sp', 'ix', 'iy'):
            setattr(Original, name, self._reg(name, ctypes.c_uint16))
        for name in 'abcdehl':
            setattr(Original, name, self._reg(name, ctypes.c_uint8))
        setattr(Original, 'iff', self._reg('iff', ctypes.c_uint8))
        for name in ('t', 'next_int'):
            setattr(Original, name, self._reg(name, ctypes.c_uint64))
        for name in ('ints', 'lost', 'rnd_n', 'edge_n'):
            setattr(Original, name, self._reg(name, ctypes.c_uint32))
        self.pc = START
        self.sp = 0x62C5

    @staticmethod
    def _reg(name, kind):
        return property(lambda s: kind.in_dll(s.z, name).value,
                        lambda s, v: setattr(kind.in_dll(s.z, name), 'value', v))

    def run(self, limit):
        return self.z.run(limit)

    def to(self, *addresses, limit=70000000):
        for x in addresses:
            self.stops[x] = 1
        hit = self.run(limit)
        for x in addresses:
            self.stops[x] = 0
        return hit

    def key(self, row, bit, down=1):
        self.keys[row] = self.keys[row] | 1 << bit if down else self.keys[row] & ~(1 << bit)

    def word(self, at):
        return self.mem[at] | self.mem[at + 1] << 8

    def screen(self, path, at=0x4000, zoom=2):
        write_screen(path, bytes(self.mem[at:at + 6912]), zoom)


def png(path, w, h, rgb):
    def chunk(t, q):
        return len(q).to_bytes(4, 'big') + t + q + zlib.crc32(t + q).to_bytes(4, 'big')
    raw = b''.join(b'\0' + bytes(rgb[y * w * 3:y * w * 3 + w * 3]) for y in range(h))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', w.to_bytes(4, 'big') + h.to_bytes(4, 'big')
                           + bytes((8, 2, 0, 0, 0))) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def write_screen(path, p, zoom=2):
    out = bytearray()
    for y in range(192):
        row = bytearray()
        for x in range(256):
            at = p[6144 + (y >> 3) * 32 + (x >> 3)]
            on = p[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1
            c = at & 7 if on else at >> 3 & 7
            v = 255 if at & 64 else 205
            row += bytes((v * (c >> 1 & 1), v * (c >> 2 & 1), v * (c & 1))) * zoom
        out += row * zoom
    png(path, 256 * zoom, 192 * zoom, out)


def rules_library():
    """The game's rules, compiled for this computer."""
    path = lambda p: os.path.join(ROOT, p)
    sources = [path(p) for p in ('test/rules/host.c', 'src/rules/siren.c', 'src/rules/act.c', 'src/rules/state.c')]
    uses = [path(p) for p in ('src/rules/rules.c', 'src/rules/rules.h', 'src/rules/act.h')]
    return shared('rules.so', sources, ('-DHOST',), uses)
