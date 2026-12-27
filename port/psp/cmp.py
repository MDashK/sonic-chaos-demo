"""Compares the dumps of psp/run.py with those of the PC build: python psp/cmp.py <scenario>      Sheet of the pictures: win/out/psp/<scenario>.png"""
import glob, os, struct, sys
from PIL import Image, ImageChops
n = sys.argv[1]; A = f'win/out/test/{n}/p/'; B = f'win/out/psp/{n}/out/'; D = 0x107c68; BASE = 0x4a8000; bad = small = 0; sheet = []
fs = sorted(os.path.basename(f) for f in glob.glob(B + 'd*.bin') if os.path.exists(A + os.path.basename(f)))
def ptr(pc, xb): return 0x00100000 <= pc < 0x20000000 and 0x08800000 <= xb < 0x0c000000      # heap and image addresses
KNOWN = {0x4a9380, 0x4a9384, 0x4a93a8}         # state of the C library
seen = {}
for f in fs:
    a, b = open(A + f, 'rb').read(), open(B + f, 'rb').read(); x = struct.unpack_from('<%dI' % (D // 4), a); y = struct.unpack_from('<%dI' % (D // 4), b)
    w = [i for i in range(D // 4) if x[i] != y[i] and not ptr(x[i], y[i]) and i * 4 + BASE not in KNOWN and not 0x4a95e0 <= i * 4 + BASE < 0x4a95e0 + 9 * 0x18000]      # but the sprite queue, never wiped
    p, q = (Image.frombytes('RGBA', (424, 240), z[D:D + 424 * 240 * 4], 'raw', 'BGRA').convert('RGB') for z in (a, b)); e = ImageChops.difference(p, q); top = max(v for _, v in e.getextrema()); big = sum(m.histogram()[255] for m in [ImageChops.lighter(ImageChops.lighter(*e.split()[:2]), e.split()[2]).point(lambda v: 255 if v > 2 else 0)]); d = e.convert('L').point(lambda v: 255 if v else 0); px = d.histogram()[255]
    small += px > 0 and not big
    for i in w: seen.setdefault(i * 4 + BASE, [0, f, x[i], y[i]])[0] += 1
    w = [i for i in w if not 0x5afbc0 <= i * 4 + BASE < 0x5afbf8 and not 0x5af9a0 <= i * 4 + BASE < 0x5af9c0]      # SDL events, which the consoles do not have; how many tiles were queued: here not the empty ones
    if w or big: bad += 1; print(f, len(w), 'words', px, 'pixels, at most', top, 'and', big, 'by more than 2;', ' '.join('%x' % (i * 4 + BASE) for i in w[:8]))
    sheet.append((p, q, d))
print(n, len(fs), 'frames compared,', bad, 'with differences;', small, 'only with colours a step or two apart')
for k in sorted(seen)[:30]: print('%x' % k, seen[k][0], seen[k][1], '%08x %08x' % tuple(seen[k][2:]))
if sheet:
    s = sheet[::max(1, len(sheet) // 6)][:6]; o = Image.new('RGB', (424 * 3, 242 * len(s)))
    for i, t in enumerate(s):
        for j, im in enumerate(t): o.paste(im, (424 * j, 242 * i))
    o.save(f'win/out/psp/{n}.png')
