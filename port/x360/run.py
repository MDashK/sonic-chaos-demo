"""Runs the Xbox 360 build (python x360/build.py BENCH) in a private copy of Xenia Canary, win/out/xenia, and compares it with the PC build.

usage: python x360/run.py <scenario> <frames> [every] [from] [real]     scenarios: tools/scripts/*.txt
       python x360/run.py -<name> <seconds>: the real clock and the pads of tools/scripts/<name>.xpad (see script() in src/os.cpp), a picture of the window every 2 s
Two may run at the same time, with I=1 and I=2 in the environment. Dumps (.data and the picture of 424 x 240) go to win/out/x360/<scenario>; the PC's come from: PORTONLY=1 bash tools/bench.sh name:frames:every:from"""
import ctypes, os, shutil, subprocess, sys, time
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(P)
n, frames = sys.argv[1], int(sys.argv[2]); every, start, real = (int(sys.argv[i]) if len(sys.argv) > i else d for i, d in ((3, 100), (4, 0), (5, 0)))
I = os.environ.get('I', ''); G = 'win/out/x360/game' + I; U = G + '/user'; X = 'win/out/xenia' + I; R = 'win/out/x360/' + n.strip('-'); secs = int(os.environ.get('SECS', 100))
if not os.path.isdir(X): os.makedirs(X); [shutil.copy('win/out/xenia/' + f, X) for f in ('xenia_canary.exe', 'xenia-canary.config.toml', 'portable.txt')]
if not os.path.isdir(G + '/cd'): shutil.copytree('../cd', G + '/cd', ignore=shutil.ignore_patterns('*.exe', '*.tsx', '*.bak'))
shutil.copy('x360/out/default.xex', G + '/default.xex'); shutil.rmtree(U, True)
if os.path.exists(U): sys.exit(U + ' is in use')
if not os.environ.get('FRESH'): os.makedirs(U + '/out'); os.makedirs(U + '/cd'); shutil.copy('../cd/save.scs', U + '/cd/')      # FRESH=1 -x: as on a console the first time, no pads
if n[0] != '-':
    shutil.copy(f'tools/scripts/{n}.txt', U + '/script.txt')
    open(U + '/bench.txt', 'w', newline='\n').write(f'SC_OUT=game:\\user\\out\nSC_SCRIPT=game:\\user\\script.txt\nSC_FRAMES={frames}\nSC_EVERY={every}\nSC_FROM={start}\nSC_REAL={real}\n')
else:
    if os.path.exists(U): shutil.copy(f'tools/scripts/{n[1:]}.xpad', U + '/pad.txt')
    secs = frames; os.makedirs('win/out/x360/shots', exist_ok=True); [os.remove('win/out/x360/shots/' + f) for f in os.listdir('win/out/x360/shots')]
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
if os.environ.get('RAW'): open(U + '/audio.raw', 'w')
busy = []; T0 = [0, 0]
def load():                                    # how busy the whole PC is: with nothing left the emulator stops and starts
    a = (ctypes.c_uint64 * 3)(); ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(a, 0), ctypes.byref(a, 8), ctypes.byref(a, 16)); i, t = a[0], a[1] + a[2]
    if T0[1] and t > T0[1]: busy.append(100 - 100 * (i - T0[0]) // (t - T0[1]))
    T0[:] = i, t
t = time.time(); p = subprocess.Popen([os.path.abspath(X + '/xenia_canary.exe'), os.path.abspath(G + '/default.xex')], cwd=X); shot = 0; done = ''
try:
    while time.time() - t < secs and p.poll() is None:
        time.sleep(1 if n[0] != '-' else 2); load(); tr = U + '/out/trace.txt'; k = 0
        if os.path.exists(tr): k = open(tr, 'rb').read().count(b'\n')
        if n[0] == '-':
            im = window(p.pid); shot += 1
            if im: im.save(f'win/out/x360/shots/{shot:03d}.png')
        elif (k >= frames or os.path.exists(U + '/out/perf.txt')): done = 'finished'; time.sleep(1); break
        lg = U + '/log.txt'
        if os.path.exists(lg) and (b'CRASH' in open(lg, 'rb').read() or b'TRAP' in open(lg, 'rb').read()): done = 'crashed'; time.sleep(1); break
finally:
    if p.poll() is None: p.kill()
shutil.rmtree(R, True); shutil.copytree(U, R, ignore=shutil.ignore_patterns('cd'))
print('PC busy, %:', *busy)
print(n, done or 'stopped', 'after %.0f s,' % (time.time() - t), k, 'frames,', len([f for f in os.listdir(U + '/out') if f.startswith('d')] if os.path.isdir(U + '/out') else []), 'dumps')
if os.path.exists(U + '/log.txt'): print(open(U + '/log.txt', errors='replace').read()[-3000:])
