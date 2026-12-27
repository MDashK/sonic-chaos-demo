"""layer 0 of the dumps as a contact sheet: shot.py out.png side cols frame..."""
import sys, os
from PIL import Image, ImageDraw
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'win', 'out', 'test', sys.argv[2]); N = 0x107c68
out, side, cols = sys.argv[1], 'p', int(sys.argv[3]); fr = [int(x) for x in sys.argv[4:]] or sorted(int(f[1:6]) for f in os.listdir(R + '/' + side) if f.endswith('.bin'))
im = Image.new('RGB', (424 * cols, 240 * ((len(fr) + cols - 1) // cols)))
for i, f in enumerate(fr):
    b = open('%s/%s/d%05d.bin' % (R, side, f), 'rb').read()[N:]
    t = Image.frombytes('RGB', (424, 240), b, 'raw', 'BGRX'); ImageDraw.Draw(t).text((3, 3), str(f), fill=(255, 0, 255)); im.paste(t, (424 * (i % cols), 240 * (i // cols)))
im.save(out)
