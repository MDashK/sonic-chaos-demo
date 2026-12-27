"""Makes data.bin, all the game's files in the PSP's own formats:  python psp/convert.py [out folder]      needs Pillow, numpy, ffmpeg and atracdenc (FFMPEG=, ATRACDENC=)

pictures   16 or 256 colours, in the block order the GE reads fastest. All but three have at most 256 colours and lose nothing; in those three the
           rarest colours take the value of the closest one
sounds     PCM, one channel when both are the same, at 22050 Hz when that loses nothing one would hear
music      ATRAC3, which the console's second processor decodes
the rest   as it is"""
import array, hashlib, os, struct, subprocess, sys, tempfile, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(P); SRC = '../cd'; OUT = sys.argv[1] if len(sys.argv) > 1 else 'psp/out'; CACHE = 'psp/out/cache'
FFMPEG = os.environ.get('FFMPEG', 'ffmpeg'); ATRAC = os.environ.get('ATRACDENC', 'atracdenc')
RAW, IMG, SND, MUS = range(4); PAD = 4096      # samples of silence after the end of a music: the encoder cuts the last ones
os.makedirs(CACHE, exist_ok=True); os.makedirs(OUT, exist_ok=True); note = []; full = [0]

def cached(kind, src, make):
    n = f'{CACHE}/{hashlib.sha1(src + kind.encode()).hexdigest()}.{kind}'
    if not os.path.exists(n): b = make(src); open(n + '.tmp', 'wb').write(b); os.replace(n + '.tmp', n)
    return open(n, 'rb').read()

def image(name, data):
    """header: width, height, bytes per pixel SDL would give, colours, bits, bytes per row; then the palette (RGBA) and the blocks"""
    im = Image.open(name); w, h = im.size
    if w > 1024: note.append(f'{name}: {w} wide, left out'); return None
    if im.mode == 'P':                         # the palette in its order: the game looks for a colour in it
        n = len(im.palette.getdata()[1]) // 3; pal = np.frombuffer(im.palette.getdata()[1], np.uint8)[:n * 3].reshape(-1, 3); al = np.full(n, 255, np.uint8); t = im.info.get('transparency')
        if isinstance(t, int): al[t] = 0
        elif t is not None: al[:min(n, len(t))] = np.frombuffer(t, np.uint8)[:n]
        pal = np.column_stack([pal, al]).astype(np.uint8); px = np.asarray(im); bpp = 1; assert px.max() < n, name
        if not (set(al) <= {0, 255} and (al == 0).sum() <= 1): bpp = 4      # SDL_image gives such a picture an alpha of its own per pixel
    else:
        bpp = {'RGB': 3, 'RGBA': 4}[im.mode]; a = np.asarray(im.convert('RGBA')).reshape(-1, 4); pal, px, n = np.unique(a.view('<u4').ravel(), return_inverse=True, return_counts=True); px = px.ravel(); n = n.copy()
        rgba = pal.view(np.uint8).reshape(-1, 4).astype(int); to = np.arange(len(pal)); worst = 0
        if len(pal) > 256:                     # the colour whose loss changes the picture least joins its neighbour, again and again
            d = ((rgba[:, None] - rgba[None]) ** 2).sum(2).astype(float); d[np.arange(len(pal)), np.arange(len(pal))] = 1e12
            while (n > 0).sum() > 256:
                j = d.argmin(1); c = d[np.arange(len(pal)), j] * n; c[n == 0] = 1e18; k = int(c.argmin()); m = int(j[k]); worst = max(worst, abs(rgba[m] - rgba[k]).max()); n[m] += n[k]; n[k] = 0; to[to == k] = m; d[k] = 1e12; d[:, k] = 1e12
        if worst: note.append(f'{name}: {len(pal)} colours, at most {worst} of 255 off')
        keep = np.flatnonzero(n); back = np.zeros(len(pal), int); back[keep] = np.arange(len(keep)); px = back[to[px]].reshape(h, w); pal = rgba[keep].astype(np.uint8)
    bits = 4 if len(pal) <= 16 else 8; px = px.astype(np.uint8); W = (w + (31 if bits == 4 else 15)) // (32 if bits == 4 else 16) * (32 if bits == 4 else 16); H = (h + 7) // 8 * 8
    a = np.pad(px, ((0, H - h), (0, W - w)), 'edge')
    if bits == 4: a = a[:, 0::2] | a[:, 1::2] << 4
    row = a.shape[1]; a = a.reshape(H // 8, 8, row // 16, 16).swapaxes(1, 2)
    return IMG, (w, h, bpp, len(pal), bits, row), pal.tobytes().ljust(1024, b'\0') + a.tobytes()

def pcm(name, *args):
    return subprocess.run([FFMPEG, '-v', 'error', '-i', name, *args, '-f', 's16le', '-c:a', 'pcm_s16le', '-'], check=True, stdout=subprocess.PIPE).stdout
def sound(name, data):
    with wave.open(name) as w: c = w.getnchannels()
    a = np.frombuffer(pcm(name, '-ar', '44100'), np.int16).reshape(-1, c).astype(float)
    if c == 2 and (abs(a[:, 0] - a[:, 1]) <= 8).all(): a = a[:, :1]; c = 1
    f = np.abs(np.fft.rfft(a[:, 0])) ** 2; cut = int(len(f) * 10500 / 22050); lost = 10 * np.log10((f[cut:].sum() + 1) / (f.sum() + 1)); rate = 22050 if lost < -30 else 44100
    b = np.frombuffer(cached(f'pcm{rate}', data, lambda _: pcm(name, '-ar', str(rate))), np.int16).reshape(-1, c if a.shape[1] == c and wave.open(name).getnchannels() == c else 2)
    b = b[:, :c]; full[0] += rate == 44100
    return SND, (rate, c, len(b)), b.astype('<i2').tobytes()
def music(name, data):
    def make(_):
        with tempfile.TemporaryDirectory() as t:
            b = pcm(name, '-ar', '44100', '-ac', '2'); w = wave.open(t + '/i.wav', 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes(b + bytes(PAD * 4)); w.close()
            subprocess.run([ATRAC, '-e', 'atrac3', '-i', t + '/i.wav', '-o', t + '/o.at3'], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); r = open(t + '/o.at3', 'rb').read(); assert r[:4] == b'RIFF', name
            return struct.pack('<I', len(b) // 4) + r
    b = cached('at3', data, make); return MUS, struct.unpack('<I', b[:4]), b[4:]

def one(f):
    n = f'{SRC}/{f}'; data = open(n, 'rb').read(); e = f.lower().rsplit('.', 1)[-1]
    return (image if e == 'png' else sound if e == 'wav' else music if e == 'ogg' else lambda *_: (RAW, (), data))(n, data)
def key(s):
    h = 2166136261
    for c in s.lower().encode(): h = (h ^ c) * 16777619 & 0xffffffff
    return h
files = sorted(os.path.relpath(os.path.join(d, f), SRC).replace('\\', '/') for d, _, fs in os.walk(SRC) for f in fs if f.rsplit('.', 1)[-1].lower() in ('png', 'wav', 'ogg', 'cra', 'crb', 'crc', 'crd', 'crl', 'crm', 'ini', 'txt', 'scs', 'bmp'))
with ThreadPoolExecutor(4) as ex: made = [(f, m) for f, m in zip(files, ex.map(one, files)) if m]
ent, body, seen, at = [], [], {}, (32 + 48 * len(made) + 63) // 64 * 64; start = at; total = {}
for f, (k, v, b) in made:                      # an entry: hash of the name, place, size, kind and up to six numbers; the same content is there once
    d = hashlib.sha1(b).digest()
    if d not in seen: seen[d] = at; body.append(b + bytes(-len(b) % 64)); at += len(body[-1]); total[k] = total.get(k, 0) + len(b)
    ent.append((key('cd/' + f), seen[d], len(b), k, *v, *[0] * (8 - len(v))))
assert len({e[0] for e in ent}) == len(ent), 'two names with one hash'
ent.sort(); b = struct.pack('<4sI', b'SCPK', len(ent)).ljust(32, b'\0') + b''.join(struct.pack('<12I', *e) for e in ent)
open(OUT + '/data.bin', 'wb').write(b.ljust(start, b'\0') + b''.join(body))
print(*note, sep='\n'); print(full[0], 'sounds at 44100 Hz'); print(len(ent), 'files,', os.path.getsize(OUT + '/data.bin') // 1024, 'KB; KB of files, pictures, sounds, music:', *[total.get(k, 0) // 1024 for k in range(4)])
