"""Checks what the PSP build gave to the speakers (win/out/psp/<scenario>/audio.raw, from RAW=1 python psp/run.py) against the music files.

usage: python psp/sound.py <scenario or file.raw> ...      which music is heard when, from where in it, how alike (1: the same; ATRAC3 comes out upside down, which nobody hears); every stretch in which it goes on as in the file is one line"""
import glob, os, subprocess, sys
import numpy as np
os.makedirs('win/out/psp/pcm', exist_ok=True); D = 4; W = 11025; N = 1 << 20; M = {}      # at 11 kHz, windows of 1 s
def low(x): x = x[:len(x) // D * D].astype(np.float32).mean(1).reshape(-1, D).mean(1); return x
for f in glob.glob('../cd/sound/Music/*.ogg'):
    k = os.path.basename(f)[:-4]; o = f'win/out/psp/pcm/{k}.raw'
    if not os.path.exists(o): subprocess.run([os.environ.get('FFMPEG', 'ffmpeg'), '-loglevel', 'error', '-y', '-i', f, '-f', 's16le', '-ac', '2', '-ar', '44100', o], check=True)
    M[k] = low(np.fromfile(o, '<i2').reshape(-1, 2))
F = {k: np.conj(np.fft.rfft(m, N)) for k, m in M.items()}; E = {k: np.concatenate(([0], np.cumsum(m.astype(np.float64) ** 2))) for k, m in M.items()}
for n in sys.argv[1:]:
    s = np.fromfile(n if os.path.exists(n) else f'win/out/psp/{n}/audio.raw', '<i2').reshape(-1, 2); a = low(s); out = []; miss = 0
    print('== %s: %.1f s, loudest %d, largest step %d' % (n, len(a) / 11025, abs(s.astype(int)).max(), abs(np.diff(s.astype(int), axis=0)).max()))
    for t in range(0, len(a) - W + 1, W // 2):
        w = a[t:t + W]; e = float((w.astype(np.float64) ** 2).sum()) ** .5; best = (0, 'silence', 0)
        if e > 30 * W ** .5:
            G = np.fft.rfft(w, N)
            for k, m in M.items():
                if len(m) < W: continue
                c = np.fft.irfft(np.conj(F[k]) * np.conj(G), N)[:len(m) - W]; i = int(abs(c).argmax()); q = abs(float(c[i])) / (e * max(float(E[k][i + W] - E[k][i]) ** .5, 1)); best = max(best, (q, k, i))
            if best[0] < .5: best = (best[0], '?', 0)
        q, k, i = best; g = i - t if k not in ('?', 'silence') else 0
        if out and out[-1][1] == k and abs(out[-1][3] - g) <= 1: out[-1][4].append(q); out[-1][2] = t
        else: out.append([t, k, t, g, [q]])
    for t, k, u, g, q in out: print('%6.1f to %5.1f s  %-22s from %6.2f s  alike %.2f to %.2f' % (t / 11025, (u + W) / 11025, k, (t + g) / 11025 if g else 0, min(q), max(q)))
