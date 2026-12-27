"""long random games on the memory-check build: seeds a..b, act 1/2, characters 0 1 2; prints bad accesses, crashes, traps"""
import random,subprocess,os,sys,shutil,time
from concurrent.futures import ThreadPoolExecutor
exe,a,b,frames,tmo=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]),float(sys.argv[5]); J=int(os.environ.get('J','3'))
R,LF,DN,UP,Z=79,80,81,82,29; ROOT=os.path.abspath('win/out/test')
ANCH={1:[(1216,1745)],2:[(128,5890)]}
def script(seed):
    r=random.Random(seed); act=1+seed%2; ch=int(os.environ.get('CHAR',seed//2%3)); L=[(950,954,Z),(1100,1104,Z),(1056,1060,LF)]; P=[]
    if act==2: P.append('C 5 597640 597600 52')
    P+=['P %d 597850 %s'%(f,('0x00000100','0x00000101','0x00000102')[ch]) for f in range(1062,1130,3)]      # 0: Sonic with Tails behind him
    t=1340
    while t<frames:
        d=r.choice([R,R,R,LF,LF,DN,UP]); n=r.randint(20,180)
        if d==DN: L.append((t,t+60,DN)); L+=[(t+15+k*9,t+18+k*9,Z) for k in range(4)]; t+=62; q=r.choice([R,LF]); L.append((t,t+90,q)); t+=90
        elif d==UP: L.append((t,t+60,UP)); L.append((t+20,t+24,Z)); t+=62; q=r.choice([R,LF]); L.append((t,t+80,q)); t+=80
        else: L.append((t,t+n,d)); L+=[(q,q+r.randint(3,25),Z) for q in range(t+r.randint(0,30),t+n,r.randint(9,60))]; t+=n
    for k in (27,4,22,20,26): L+=[(q,q+r.randint(2,30),k) for q in range(1340+r.randint(0,400),frames,r.randint(200,900))]
    if r.random()<.5: L+=[(q,q+4,40) for f0 in range(1500+r.randint(0,300),frames,r.randint(400,1200)) for q in (f0,f0+r.randint(8,90))]
    if r.random()<.6: P+=['P %d 596f80 %d'%(f,r.choice([0,5,30,60])) for f in range(1400,frames,r.choice([97,240,600]))]
    # placed near objects of the level now and then
    if len(sys.argv)>6:
        import json; pts=json.load(open(sys.argv[6]))[str(act)]
        for f in range(1500,frames,r.randint(350,700)):
            x,y=r.choice(pts); x+=r.randint(-120,120); y-=r.randint(20,90)
            P+=['P %d 597ccc %.1f'%(f,x),'P %d 597cd0 %.1f'%(f,y),'P %d 5af910 %d'%(f,x-212),'P %d 5af914 %d'%(f,y-120),'P %d 597cd8 0.0'%f]
    if os.environ.get('SPEED'):
        for f in range(1400,frames,r.randint(60,160)): P+=['P %d 597ce4 %.1f'%(f,r.choice([-20,-16,-13,13,16,20]))]
        r.shuffle(P)
    P=P[:250]; L=L[:500]
    return act,ch,P,L
def menus(seed):
    """buttons at random from the title on; deaths and few lives, to come back to the menus often"""
    r=random.Random(seed); L=[]; P=[]; t=440
    while t<frames:
        k=r.choice([Z,Z,Z,Z,40,40,R,LF,R,LF,DN,UP,27,4,22,20,26]); n=r.choice([2,3,4,8,30,60]); L.append((t,t+n,k)); t+=r.choice([3,9,20,40,60])
    for f in range(1300,frames,r.randint(230,500)): P+=['P %d 597cd0 14000.0'%f]
    for f in range(1200,frames,300): P+=['P %d 596f70 %d'%(f,r.choice([0,1,1,2]))]
    return 0,'-',P[:250],L[:500]
def one(seed):
    act,ch,P,L=(menus if seed>=1000 else script)(seed); D=f'{ROOT}/fz{seed%J}'; w=os.path.abspath(f'win/out/fz/{seed}'); shutil.rmtree(w,True); os.makedirs(w,exist_ok=True); os.makedirs(D,exist_ok=True)
    for f in os.listdir(ROOT+'/run/port'):
        if f.lower().endswith('.dll') and not os.path.exists(f'{w}/{f}'): os.link(f'{ROOT}/run/port/{f}',f'{w}/{f}')
    subprocess.run(['cmd','/c','mklink','/J',w.replace('/','\\')+'\\cd',(ROOT+'/run/port/cd').replace('/','\\')],stdout=subprocess.DEVNULL)
    s=f'{w}/s.txt'; open(s,'w').write('\n'.join(P+['%d %d %d'%q for q in L])+'\n')
    e=dict(os.environ,SC_SCRIPT=s,SC_FRAMES=str(frames),SC_EVERY='0',SC_NODRAW='1',SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',SC_OUT=w); t=time.time()
    try: rc=subprocess.run([os.path.abspath(exe)],cwd=w,env=e,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=tmo).returncode
    except subprocess.TimeoutExpired: rc='timeout'
    n=sum(1 for _ in open(w+'/trace.txt')); log=[l.rstrip() for l in open(w+'/log.txt',errors='replace') if not l.startswith(('frame','Sonic'))]
    pass; subprocess.run(['cmd','/c','rmdir',w.replace('/','\\')+'\\cd'])
    if not log and rc==0: shutil.rmtree(w,True)
    return seed,act,ch,rc,n,round(time.time()-t,1),log
if __name__=='__main__':
    seen={}
    with ThreadPoolExecutor(J) as ex:
        for s,act,ch,rc,n,t,log in ex.map(one,range(a,b)):
            print(f'seed {s} act {act} char {ch} exit {rc} frames {n} {t}s',*log[:14],sep='\n   ' if log else ' ',flush=True)
