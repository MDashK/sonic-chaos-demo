"""v3cmp.py scenario [out.png cols] : .data of the Vita run (win/out/v3k) against the PC port (win/out/test/x/p), and a sheet of the screens"""
import sys, os, glob, struct
import numpy as np
from PIL import Image
B = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'win', 'out'); n = sys.argv[1]; V = B + '/v3k/' + n; P = B + '/test/' + n + '/p'
N = 0x107c68; tot = 0; seen = {}
for f in sorted(glob.glob(V + '/d*.bin')):
    g = P + '/' + os.path.basename(f)
    if not os.path.exists(g): continue
    a = np.fromfile(f, '<u4', N // 4); b = np.fromfile(g, '<u4', N // 4); tot += 1
    ptr = ((a >= 0x81000000) & (a < 0xa0000000) & (b >= 0x10000) & (b < 0x80000000))          # heap and image addresses
    for i in np.where((a != b) & ~ptr)[0]: seen.setdefault(0x4a8000 + int(i) * 4, []).append((int(os.path.basename(f)[1:6]), int(b[i]), int(a[i])))
KNOWN = {0x4a9380, 0x4a9384, 0x4a93a8}
seen = {k: v for k, v in seen.items() if k not in KNOWN}
print(n, 'frames compared', tot, 'words that differ', len(seen))
for k, v in list(seen.items())[:25]: print('  %x' % k, len(v), 'first frame %d: PC %08x Vita %08x' % v[0])
s = sorted(glob.glob(V + '/s*.raw'))
if len(sys.argv) > 2 and s:
    c = int(sys.argv[3]); w, h = 480, 272; o = Image.new('RGB', (c * w, (len(s) + c - 1) // c * h))
    for i, f in enumerate(s): o.paste(Image.fromarray(np.fromfile(f, 'u1').reshape(544, 960, 4)[..., 2::-1].copy()).resize((w, h)), (i % c * w, i // c * h))
    o.save(sys.argv[2])
