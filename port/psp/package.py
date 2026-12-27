"""PSP: builds without the test bench and makes psp/deploy/PSP/GAME/SonicChaos, the folder to copy to the memory stick. The elf with the names of the functions
goes to psp/elf: python psp/package.py <version>      (Windows; the build itself runs in WSL). psp/out/data.bin comes from psp/convert.py"""
import gzip, os, shutil, struct, subprocess, sys
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(P); v = sys.argv[1]; D = 'psp/deploy/PSP/GAME/SonicChaos'
w = '/mnt/' + P[0].lower() + P[2:].replace('\\', '/'); t = os.path.exists('psp/out/EBOOT.PBP') and os.path.getmtime('psp/out/EBOOT.PBP')
r = subprocess.run([os.environ['SYSTEMROOT'] + '/System32/wsl.exe', '-d', 'Ubuntu', '--', 'bash', w + '/psp/build.sh'], capture_output=True, stdin=subprocess.DEVNULL, env={'SYSTEMROOT': os.environ['SYSTEMROOT']})
if r.returncode or os.path.getmtime('psp/out/EBOOT.PBP') == t: sys.exit((r.stdout + r.stderr).decode(errors='replace')[-1500:])
b = open('psp/out/sonicchaos.elf', 'rb').read(); e = open('psp/out/EBOOT.PBP', 'rb').read(); n = struct.unpack('<9I', e[4:40])[1:]
if b'pad.txt' in b: sys.exit('this is the test build')
if n[1] == n[0] or n[2] - n[1] < 1000 or n[5] - n[4] < 1000: sys.exit('no icon')
shutil.rmtree('psp/deploy', True); os.makedirs(D); shutil.copy('psp/out/EBOOT.PBP', D); shutil.copy('psp/out/data.bin', D)
os.makedirs('psp/elf', exist_ok=True); gzip.open(f'psp/elf/sonicchaospsp-{v}.elf.gz', 'wb').write(b)
for f in os.listdir(D): print(f'{D}/{f}', '%.1f MB' % (os.path.getsize(D + '/' + f) / 1e6))
