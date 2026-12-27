"""tools/look.py scenario from to step [cols] [exe]   runs a scenario on the PC port and puts its pictures in win/out/look.png; prints where the players are"""
import subprocess,os,sys,struct,glob,shutil
from PIL import Image
n,a,z,st=sys.argv[1],*map(int,sys.argv[2:5]); c=int(sys.argv[5]) if len(sys.argv)>5 else 4; exe=sys.argv[6] if len(sys.argv)>6 else 'win/out/sonicchaos.exe'
d=os.path.abspath('win/out/look'); shutil.rmtree(d,True); os.makedirs(d); P='win/out/test/run/port'; shutil.copy(exe,P+'/look.exe'); shutil.copy('../cd/save.scs',P+'/cd/save.scs')
e=dict(os.environ,SC_OUT=d,SC_SCRIPT=os.path.abspath(f'tools/scripts/{n}.txt'),SC_FRAMES=str(z),SC_EVERY=str(st),SC_FROM=str(a),SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
print('exit',subprocess.run([os.path.abspath(P+'/look.exe')],cwd=P,env=e,timeout=90,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode); os.remove(P+'/look.exe')
F=sorted(glob.glob(d+'/d*.bin')); W=Image.new('RGB',(c*426,(len(F)+c-1)//c*242)); q=0x597cc0-0x4a8000
for i,f in enumerate(F):
    b=open(f,'rb').read(); W.paste(Image.frombytes('RGBA',(424,240),b[-424*240*4:],'raw','BGRA').convert('RGB'),(i%c*426,i//c*242))
    print(f[-9:-4],*('%d:(%d,%d) act %d'%(b[p],*struct.unpack_from('<ff',b,p+0xc),struct.unpack_from('<H',b,p+0x7c5c)[0]) for p in (q,q+0x7d90)[:max(1,b[0x597caf-0x4a8000])]),'choice',b[0x597850-0x4a8000],'extra',b[0x59786c-0x4a8000])
W.save('win/out/look.png'); shutil.rmtree(d,True)
