"""Builds the Xbox 360 version: x360/out/default.xex (needs Visual Studio 2022 with the RXDK-360 clang toolset).

usage: python x360/build.py [DEFINE ...]        e.g. BENCH for the test bench
The project compiles x360/obj/game*.cpp, made here: each one takes some of gen/*.c, which as C++ get the memory types of src/le.h."""
import glob, hashlib, os, re, shutil, subprocess, sys
H = os.path.dirname(os.path.abspath(__file__)); os.chdir(H)
MS = os.environ.get('MSBUILD', r'E:\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\MSBuild.exe'); N = 8

def put(p, s):
    if not os.path.exists(p) or open(p, encoding='utf-8').read() != s: open(p, 'w', encoding='utf-8', newline='\n').write(s)

os.makedirs('obj/src', exist_ok=True)
try: import msvcrt; lock = open('obj/lock', 'w'); msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)      # two at once would write the same files
except OSError: sys.exit('another build is running')
# XexTool looks for the console's own functions in every library of the folder it is given: with the SDK's 2.6 GB that takes minutes, and these two have them all
X = os.environ.get('RXDK360', r'E:\RXDK-360') + '/lib/xbox/'; os.makedirs('obj/xdk', exist_ok=True)
for f in ('xboxkrnl.lib', 'xapilib.lib'):
    if not os.path.exists('obj/xdk/' + f): shutil.copy(X + f, 'obj/xdk/' + f)
groups = [[0, i, []] for i in range(N)]
for z, f in sorted(((os.path.getsize(f), os.path.basename(f)) for f in glob.glob('../gen/*.c')), reverse=True):
    g = min(groups); g[0] += z; g[2].append(f)
srcs = {}
for _, i, fs in groups:
    p = f'obj/src/game{i}.cpp'; put(p, ''.join(f'#include "../../../gen/{f}"\n' for f in sorted(fs))); srcs[p] = ['../gen/' + f for f in fs]
for f in ('rt', 'native', 'harness', 'host', 'batch'): put(f'obj/src/{f}.cpp', f'#include "../../../src/{f}.c"\n'); srcs[f'obj/src/{f}.cpp'] = [f'../src/{f}.c']
# the toolset does not follow headers: an object goes when anything its source takes has changed, or the defines have
defs = ' '.join(sys.argv[1:]); heads = glob.glob('../src/*.h') + glob.glob('../gen/*.h') + glob.glob('src/*.h') + glob.glob('shaders/*.h')
for f in glob.glob('src/*.cpp'): srcs[f] = [f]
base = hashlib.md5(defs.encode())
for f in sorted(heads): base.update(open(f, 'rb').read())
gone = 0; new = {}
for f, inc in srcs.items():
    m = base.copy(); o = 'obj/src_' + os.path.splitext(os.path.basename(f))[0]      # what the toolset calls the objects of src/ and obj/src/
    for x in sorted(set(inc + [f])): m.update(open(x, 'rb').read())
    if not os.path.exists(o + '.md5') or open(o + '.md5').read() != m.hexdigest():
        gone += 1
        if os.path.exists(o + '.o'): os.remove(o + '.o')
        new[o] = m.hexdigest()
print(gone, 'to compile', flush=True)
o = ''
for p in ['vorbis'] * (not os.path.exists('obj/vorbis/vorbis.lib')) + ['sonicchaos']:
    r = subprocess.run([MS, p + '.vcxproj', '/nologo', '/v:m', '/p:Configuration=Release', '/p:Platform=Xbox 360', '/p:RxdkXdkLibDir=' + os.path.abspath('obj/xdk'), '/p:ExtraDefines=' + '%3B'.join(sys.argv[1:])], capture_output=True, text=True, errors='replace')
    o += r.stdout + r.stderr
    if r.returncode: break
for k, v in new.items():
    if os.path.exists(k + '.o'): open(k + '.md5', 'w').write(v)      # only what did get compiled counts as up to date
open('obj/build.log', 'w', encoding='utf-8').write(o)
seen = []
for l in o.splitlines():
    if re.search(r'error|undefined|->', l) and l not in seen: seen.append(l)
print('\n'.join(l[:300] for l in seen[:40]) or o[-1500:]); print('exit', r.returncode); sys.exit(r.returncode)
