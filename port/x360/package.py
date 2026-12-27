"""Xbox 360: builds without the test bench and makes x360/deploy/Sonic Chaos, the folder to copy to the console: default.xex and the game's cd folder,
without the editor, the map sources and the leftovers. The elf with the names of the functions goes to x360/elf: python x360/package.py <version>"""
import gzip, os, shutil, subprocess, sys
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(P); v = sys.argv[1]; D = 'x360/deploy/Sonic Chaos'
if subprocess.run([sys.executable, 'x360/build.py']).returncode: sys.exit(1)
b = open('x360/out/default.elf', 'rb').read()
if b'pad.txt' in b: sys.exit('this is the test build')
shutil.rmtree(D, True); shutil.copytree('../cd', D + '/cd', ignore=shutil.ignore_patterns('*.exe', '*.tsx', 'temp*.png', '*.bak')); shutil.copy('x360/out/default.xex', D)
os.makedirs('x360/elf', exist_ok=True); gzip.open(f'x360/elf/sonicchaos360-{v}.elf.gz', 'wb').write(b)
n = [os.path.join(r, f) for r, _, fs in os.walk(D) for f in fs]; print(len(n), 'files,', '%.1f MB' % (sum(map(os.path.getsize, n)) / 1e6), 'in', D)
