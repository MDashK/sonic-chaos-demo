"""walls.py seed0 seed1 frames: random games all over the level; every time a player goes into or through a wall"""
import sys,os,re,collections
a=sys.argv; sys.argv=['x',os.environ.get('EXE','win/out/check.exe'),a[1],a[2],a[3],'50','tools/pts.json']; sys.path.insert(0,'tools'); import fuzz
from concurrent.futures import ThreadPoolExecutor
n=0; C=collections.Counter(); show=int(os.environ.get('SHOW','12'))
with ThreadPoolExecutor(int(os.environ.get('J','3'))) as ex:
    for s,act,ch,rc,fr,t,log in ex.map(fuzz.one,range(int(a[1]),int(a[2]))):
        act,ch,P,L=fuzz.script(s); pl=[int(p.split()[1]) for p in P if '597ccc' in p]; n+=1; last=-99
        if rc!=0: print('seed',s,'exit',rc)
        for l in log:
            m=re.search(r'(KEPT OUT|FREED) frame (\d+).*?(way \d|:)',l)
            if not m: continue
            f=int(m[2]); near=any(-3<=f-q<60 for q in pl); C[(m[1],m[3],'just placed' if near else 'in play')]+=1
            if show>0 and not near: show-=1; print('seed',s,'act',act,'char',ch,l)
print(n,'games',dict(C))
