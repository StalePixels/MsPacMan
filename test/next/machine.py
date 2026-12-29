"""Starts the program on a Next in the emulator, through pinesy-harness.

MSPACMAN_HARNESS is the folder of pinesy-harness, which boots NextZXOS from a copy of an
SD card image. The emulator has no sound card in any test.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
WORK = os.path.join(ROOT, 'build', 'test')
START = 12.0            # seconds: the title is there


def build():
    if os.environ.get('MSPACMAN_BUILD'):
        return os.environ['MSPACMAN_BUILD']
    return os.path.join(ROOT, 'build', 'debug' if '-d' in sys.argv else 'release')


def run(name, seconds, keys=(), snaps=(), env=None, tape=True, fast=True, lines=()):
    """Returns the folder of the run and its exit code. keys: (time, text)."""
    harness = os.environ.get('MSPACMAN_HARNESS') or sys.exit('MSPACMAN_HARNESS is not set: the folder of pinesy-harness')
    os.makedirs(WORK, exist_ok=True)
    scn = os.path.join(WORK, name + '.scn')
    text = [f'put {build()}/MsPacMan.nex /pac/MsPacMan.nex']
    if tape:
        text.append(f'put {ROOT}/original/MSPACMAN.TAP /pac/MSPACMAN.TAP')
    text += ['autostart .cd "/pac"', 'autostart .nexload MsPacMan.nex', 'keytiming 0.2 0.1 0.1']
    if fast:
        text += ['no-network', 'mame -nothrottle']
    text += [f'key {t} {k}' for t, k in keys] + [f'seconds {seconds}'] + list(lines)
    if snaps:
        text.append('snap ' + ' '.join(map(str, snaps)))
    open(scn, 'w').write('\n'.join(text) + '\n')
    e = dict(os.environ, PAC_MAP=os.path.join(build(), 'tmp', 'MsPacMan.map'), PINESY_HARNESS_PROBE=os.path.join(HERE, 'probe.lua'))
    e.update(env or {})
    r = subprocess.run([os.path.join(harness, 'run.py'), scn], env=e, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    m = re.search(r'^run dir\S*\s+(\S+)', r.stdout, re.M)
    if not m:
        sys.exit(r.stdout[-2000:])
    return m[1], r.returncode


def sheet(folder, out, columns=4, zoom=1):
    """The pictures of a run on one sheet, 320 x 256 pixels each."""
    from PIL import Image
    snap = os.path.join(folder, 'snap')
    shots = sorted(x for x in os.listdir(snap) if x.startswith('snap-') and x.endswith('.png'))
    rows = (len(shots) + columns - 1) // columns
    im = Image.new('RGB', (columns * (320 * zoom + 4), rows * (256 * zoom + 4)), (70, 70, 70))
    for n, s in enumerate(shots):
        one = Image.open(os.path.join(snap, s)).convert('RGB')
        one = one.resize((one.width // 2, one.height), 0).crop((16, 16, 336, 272))
        im.paste(one.resize((320 * zoom, 256 * zoom), 0), (n % columns * (320 * zoom + 4), n // columns * (256 * zoom + 4)))
    im.save(out)
