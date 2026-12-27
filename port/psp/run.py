"""Runs the PSP build with the test bench (X=-DBENCH bash psp/build.sh) in a private copy of PPSSPP, win/out/ppsspp, to be compared with the PC build by psp/cmp.py.

usage: python psp/run.py <scenario> <frames> [every] [from] [real]     scenarios: tools/scripts/*.txt
       python psp/run.py -<name> <seconds>: the real clock and the buttons of tools/scripts/<name>.xpad (see pads_read in src/os.c), a picture of the window every 2 s
In the environment: I=1, 2...: several at the same time, each in a copy of its own; HW=1: pictures by the PC's graphics card, not by software (faster, less exact);
MODEL=0: a PSP-1000, with 32 MB; EAT=KB: so much less memory; FRESH=1: without a save; RAW=1: the sound to audio.raw; GAME=folder: another build. Dumps go to win/out/psp/<scenario>"""
import ctypes, os, re, shutil, subprocess, sys, time
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(P); E = os.environ.get
n, frames = sys.argv[1], int(sys.argv[2]); every, start, real = (int(sys.argv[i]) if len(sys.argv) > i else d for i, d in ((3, 100), (4, 0), (5, 0)))
X = 'win/out/ppsspp' + E('I', ''); S = X + '/memstick/PSP/SYSTEM'; G = X + '/memstick/PSP/GAME/SonicChaos'; U = G + '/user'; R = 'win/out/psp/' + n.strip('-'); secs = int(E('SECS', 100)); B = E('GAME', 'psp/out/bench')
if not os.path.isdir(X): shutil.copytree('win/out/ppsspp', X, ignore=shutil.ignore_patterns('SonicChaos'))
os.makedirs(G, exist_ok=True); shutil.rmtree(U, True); shutil.copy(B + '/EBOOT.PBP', G)
if not os.path.exists(G + '/data.bin') or os.path.getmtime(G + '/data.bin') < os.path.getmtime('psp/out/data.bin'):
    if os.path.exists(G + '/data.bin'): os.remove(G + '/data.bin')
    os.link('psp/out/data.bin', G + '/data.bin')
ini = open('win/out/ppsspp/base.ini', encoding='utf-8-sig').read(); new = {'SoftwareRenderer': 'False' if E('HW') else 'True', 'PSPModel': E('MODEL', '1'), 'EnableLogging': 'True', 'CPUSpeed': '0' if real or n[0] == '-' else '1000'}
for k, v in new.items(): ini = re.sub(r'(?m)^%s = .*$' % k, f'{k} = {v}', ini)
os.makedirs(S, exist_ok=True); open(S + '/ppsspp.ini', 'w', encoding='utf-8-sig').write(ini)
if not E('FRESH'): os.makedirs(U + '/out'); os.makedirs(U + '/cd'); shutil.copy('../cd/save.scs', U + '/cd/')
if n[0] != '-':
    shutil.copy(f'tools/scripts/{n}.txt', U + '/script.txt')
    open(U + '/bench.txt', 'w', newline='\n').write(f'SC_OUT=user/out\nSC_SCRIPT=user/script.txt\nSC_FRAMES={frames}\nSC_EVERY={every}\nSC_FROM={start}\nSC_REAL={real}\nSC_EAT={E("EAT", 0)}\n')
else:
    if os.path.exists(U): shutil.copy(f'tools/scripts/{n[1:]}.xpad', U + '/pad.txt')
    secs = frames
if os.path.isdir(R + '_shots'): shutil.rmtree(R + '_shots')      # not those of an earlier run
if E('RAW'): open(U + '/audio.raw', 'w')
def window(pid):                               # the emulator's window, also when it is behind others
    from ctypes import wintypes as w; from PIL import Image; u, g = ctypes.windll.user32, ctypes.windll.gdi32; found = []
    for f in (u.GetDC, u.GetWindowDC, g.CreateCompatibleDC, g.CreateCompatibleBitmap, g.SelectObject): f.restype = ctypes.c_void_p
    @ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
    def each(h, _):
        q = w.DWORD(); u.GetWindowThreadProcessId(ctypes.c_void_p(h), ctypes.byref(q)); c = w.RECT(); u.GetClientRect(ctypes.c_void_p(h), ctypes.byref(c))
        if q.value == pid and u.IsWindowVisible(ctypes.c_void_p(h)) and c.right > 300: found.append((h, c.right, c.bottom))
        return True
    u.EnumWindows(each, None)
    if not found: return None
    h, x, y = found[0]; V = ctypes.c_void_p; dc = V(u.GetDC(V(h))); m = V(g.CreateCompatibleDC(dc)); b = V(g.CreateCompatibleBitmap(dc, x, y)); g.SelectObject(m, b); u.PrintWindow(V(h), m, 3)
    head = (ctypes.c_uint32 * 10)(40, x, (1 << 32) - y, 1 | 32 << 16); o = ctypes.create_string_buffer(x * y * 4); g.GetDIBits(m, b, 0, y, o, head, 0); g.DeleteObject(b); g.DeleteDC(m); u.ReleaseDC(V(h), dc)
    return Image.frombytes('RGBX', (x, y), o.raw, 'raw', 'BGRX').convert('RGB')
si = subprocess.STARTUPINFO(); si.dwFlags = 1; si.wShowWindow = 4      # shown, without taking the keyboard from whoever is at the PC
log = X + '/ppsspp.log'; os.path.exists(log) and os.remove(log)
t = time.time(); p = subprocess.Popen([os.path.abspath(X + '/PPSSPPWindows64.exe'), '--log=' + os.path.abspath(log), os.path.abspath(G + '/EBOOT.PBP')], cwd=X, startupinfo=si); shot = k = 0; done = ''
try:
    while time.time() - t < secs and p.poll() is None:
        time.sleep(1 if n[0] != '-' else 2); tr = U + '/out/trace.txt'; lg = U + '/log.txt'
        if os.path.exists(tr): k = open(tr, 'rb').read().count(b'\n')
        if n[0] == '-' or E('SHOTS'):
            im = window(p.pid); shot += 1
            if im: os.makedirs(R + '_shots', exist_ok=True); im.save(f'{R}_shots/{shot:03d}.png')
        if n[0] != '-' and (k >= frames or os.path.exists(U + '/out/perf.txt')): done = 'finished'; time.sleep(1); break
        if os.path.exists(lg) and (b'CRASH' in open(lg, 'rb').read() or b'TRAP' in open(lg, 'rb').read()): done = 'crashed'; time.sleep(1); break
finally:
    if p.poll() is None: p.kill(); p.wait()
shutil.rmtree(R, True); shutil.copytree(U, R, ignore=shutil.ignore_patterns('cd') if n[0] != '-' else None); os.path.exists(log) and shutil.copy(log, R)
print(n, done or 'stopped', 'after %.0f s,' % (time.time() - t), k, 'frames,', len([f for f in os.listdir(U + '/out') if f.startswith('d')] if os.path.isdir(U + '/out') else []), 'dumps')
if os.path.exists(U + '/log.txt'): print(open(U + '/log.txt', errors='replace').read()[-3000:])
if os.path.exists(log):
    seen = {}
    for l in open(log, errors='replace'):
        m = re.search(r' ([EW])\[(\w+)\]:? *(.*)', l)
        if m: q = m[2] + ' ' + re.sub(r'\b[0-9a-f]{6,8}\b|\d+', '#', m[3])[:150]; seen.setdefault(q, [0, m[3][:200]])[0] += 1
    for q, (c, l) in sorted(seen.items(), key=lambda v: -v[1][0])[:14]: print('PPSSPP x%d %s: %s' % (c, q.split()[0], l))
