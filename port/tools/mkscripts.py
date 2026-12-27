"""writes tools/scripts/*.txt (input + pokes for the test bench)"""
import random, os
def w(n,L,P=()): open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'scripts',n+'.txt'),'w').write(''.join(q+'\n' for q in P)+''.join('%d %d %d\n'%q for q in sorted(L)))
R,LF,DN,UP,Z=79,80,81,82,29
s=[(950,954,Z),(1100,1104,Z)]
F=lambda f,a,v:'P %d %x %s'%(f,a,v)
ACT2='C 5 597640 597600 52'
rings=lambda a,b:[F(f,0x596f80,'50') for f in range(a,b,60)]
def mash(seed,a,b,lo=15,hi=60,right=.5):
    r=random.Random(seed); L=[]; t=a
    while t<b:
        n=r.randint(lo,hi); L.append((t,t+n,R if r.random()<right else LF)); L.append((t,t+r.randint(5,22),Z)); t+=n
    return L
def play(seed,a,b):
    r=random.Random(seed); L=[]; t=a
    while t<b:
        d=r.choice([R,R,R,R,LF,DN]); n=r.randint(30,160)
        if d==DN: L.append((t,t+60,DN)); L+=[(t+15+k*9,t+18+k*9,Z) for k in range(4)]; t+=62; L.append((t,t+90,R)); t+=90
        else: L.append((t,t+n,d)); L+=[(q,q+r.randint(3,25),Z) for q in range(t,t+n,r.randint(28,60))]; t+=n
    return L
w('run',s+[(1350,4200,R)]+[(t,t+20,Z) for t in range(1420,4200,75)])
w('rnd',s+play(5,1340,4200))
# character chosen in the save menu, 0x597850: 0 Sonic+Tails, 1 Sonic, 2 Tails
CH=lambda v:[F(f,0x597850,v) for f in range(1062,1130,3)]
fly=[(1350,4200,R)]+[(t+k,t+k+6,Z) for t in range(1450,4200,170) for k in (0,24,40,56,72)]
NS=[(1056,1060,LF)]                       # to the left: the no-save slot, the one that uses 0x597850
w('tails',s+NS+fly,CH('0x00000102'))
# Sonic with Tails behind him, chosen in the menu (only in the port: the original skips that choice)
DUO=NS+[(1080,1083,DN)]
w('duo',s+DUO+play(21,1340,4200))
w('duorun',s+NS+[(1080,1083,UP),(1088,1091,UP)]+[(1350,4200,R)]+[(t,t+20,Z) for t in range(1420,4200,75)])
w('push',s+NS+[(1350,4200,R)],CH('0x00000102'))      # Tails runs into a wall and pushes it (from 1698 on)
w('both',s+NS+play(21,1340,4200),CH('0x00000100'))
w('boss1',s+[(1350,1560,R)]+mash(9,1560,4200),[F(5,0x4a3594,'14900.0'),F(5,0x4a3598,'1440.0')]+rings(1400,4200))
w('act2',s+play(3,1340,4200),[ACT2]+rings(1400,4200))
def at(f,x,y): return [F(f,0x597ccc,'%.1f'%x),F(f,0x597cd0,'%.1f'%y),F(f,0x5af910,x-212),F(f,0x5af914,y-120)]
import sys
BX,BY=5480,2300                                 # in front of the boss of Act 2
w('boss2',s+[(1420,1500,R)]+mash(11,1500,4200),[ACT2]+at(1400,BX,BY)+rings(1400,4200))
# the boss of Act 1 with one hit left and the player put on it while jumping: sign, score tally, Act 2 by the game itself
hit=[(f,f+12,Z) for f in range(1800,2000,40)]
w('clear',s+[(1350,1560,R)]+mash(9,1560,1800)+hit+mash(4,2100,5400),[F(5,0x4a3594,'14900.0'),F(5,0x4a3598,'1440.0'),F(1790,0x591810,'1')]
  +['C %d 597ccc 5911a0 8'%(f+16) for f in range(1800,2000,40)]+rings(1400,5400))
# the peel out (port only): full charge and nothing else; with right held, then a jump; let go too early, then to the left;
# Tails, who has none; the charge ended by something else; and two spin dashes for comparison
up=lambda a,b:[(a,b,UP),(a+20,a+24,Z)]
w('peel1',s+up(1420,1490))
w('peel2',s+up(1420,1490)+[(1488,1800,R),(1600,1610,Z)])
w('peel3',s+up(1420,1455)+[(1500,1504,LF)]+up(1540,1610))
w('peel4',s+NS+up(1420,1490),CH('0x00000102'))
w('peel5',s+up(1420,1560),[F(1465,0x59f964,'0x0')])
w('peel6',s+[(1420,1470,DN),(1440,1443,Z),(1450,1453,Z)]+up(1700,1770))
# spin dash through a shield monitor of Act 1 (12912,1808) at 12, and far away before the picture in it has risen: the port gives the
# shield all the same (0x59f984 = 1 by frame 1568), the original only when the player is put back near it at 1700
w('shield',s+[(1452,1455,LF),(1470,1520,DN)]+[(t,t+3,Z) for t in range(1480,1512,8)],at(1400,13018,1768)+[F(f,0x597ce4,'-12.0') for f in range(1530,1556,2)]
  +[F(f,0x597ccc,'12380.0') for f in range(1548,1700)]+[F(f,0x597cd8,'0.0') for f in range(1548,1700,4)]+[F(1700,0x597ccc,'12800.0'),F(1700,0x597cd0,'1770.0')])
# falls out of the level: once with lives left, then with the last one (game over)
w('die',s+play(8,1340,5400),[F(1500,0x597cd0,'4000.0'),F(2200,0x596f70,'1'),F(2300,0x597cd0,'4000.0')])
# the last part of the Act 2 boss (0x591e90), beaten (0x591e12 = hits left): explosions, tally, back to the intro
w('end2',s+[(1420,1500,R)]+mash(11,1500,4200),[ACT2]+at(1400,BX,BY)+[F(2000,0x591e90,'1'),F(2300,0x591e10,'0')]+rings(1400,2600))
w('duoclear',s+DUO+[(1350,1560,R)]+mash(9,1560,1800)+hit+mash(4,2100,5400),[F(5,0x4a3594,'14900.0'),F(5,0x4a3598,'1440.0'),F(1790,0x591810,'1')]
  +['C %d 597ccc 5911a0 8'%(f+16) for f in range(1800,2000,40)]+rings(1400,5400))
w('duodie',s+DUO+play(8,1340,5400),[F(1500,0x597cd0,'4000.0'),F(2200,0x596f70,'1'),F(2300,0x597cd0,'4000.0')])
w('duoact2',s+DUO+play(3,1340,4200),[ACT2]+rings(1400,4200))
w('duoboss2',s+DUO+[(1420,1500,R)]+mash(11,1500,4200),[ACT2]+at(1400,BX,BY)+rings(1400,4200))
# the same in the third slot, which is new: it has to be kept in the save file
w('duosave',[(950,954,Z),(1050,1053,R),(1070,1073,R),(1090,1093,DN),(1110,1114,Z)]+[(1350,4200,R)])
