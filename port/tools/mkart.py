"""vita/sce_sys from the game's own art: icon0 128x128, bg 840x500, startup 280x158 (PNG, 8-bit palette, as the LiveArea wants)"""
from PIL import Image
import sys, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'vita', 'sce_sys')
shot = Image.open(sys.argv[1]).convert('RGB')                 # 424x240 title screen
def save(i, n): i.convert('RGB').quantize(255, dither=Image.Dither.FLOYDSTEINBERG).save(os.path.join(R, n), optimize=True)
W, H = shot.size
save(shot.resize((884, 500), Image.LANCZOS).crop((22, 0, 862, 500)), 'livearea/contents/bg.png')
save(shot.resize((280, 158), Image.LANCZOS), 'livearea/contents/startup.png')
box = [int(v) for v in sys.argv[2:6]]; save(shot.crop(box).resize((128, 128), Image.LANCZOS), 'icon0.png')
