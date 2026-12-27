"""Is what the PSP shows the game's picture? The window of the emulator (SHOTS=1 python psp/run.py <scenario> ... 2) against the PC's pictures (win/out/test/<scenario>/p) made 480x272.

usage: python psp/screen.py <scenario> ...     for each shot the PC picture most like it, and how far off (mean difference, 0 to 255)"""
import glob, sys
import numpy as np
from PIL import Image
D = 0x107c68
for n in sys.argv[1:]:
    pc = {}
    for f in sorted(glob.glob(f'win/out/test/{n}/p/d*.bin')):
        z = open(f, 'rb').read(); pc[f[-9:-4]] = np.asarray(Image.frombytes('RGBA', (424, 240), z[D:D + 424 * 240 * 4], 'raw', 'BGRA').convert('RGB').resize((480, 272), Image.BILINEAR)).astype(int)
    for f in sorted(glob.glob(f'win/out/psp/{n}_shots/*.png')):
        im = Image.open(f); a = np.asarray(im.resize((480, 272), Image.BOX)).astype(int); m = a.max(2) > 12; x, y = np.nonzero(m.any(0))[0], np.nonzero(m.any(1))[0]
        r = sorted((float(abs(a - p).mean()), k) for k, p in pc.items()); print(n, f[-7:-4], 'black' if not len(x) else f'lit {x.min()},{y.min()} to {x.max() + 1},{y.max() + 1}', 'nearest', *(f'{k} {d:.1f}' for d, k in r[:2]))
