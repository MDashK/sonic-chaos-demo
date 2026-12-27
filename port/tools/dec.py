"""print cleaned Ghidra output for functions: dec.py out.c addr|str ..."""
import re, sys
t=open(sys.argv[1],encoding='utf8',errors='replace').read()
F={int(p[:8],16):p[9:] for p in re.split(r'(?m)^// (?=[0-9a-f]{8}$)',t)[1:]}
def clean(s):
    s=re.sub(r'(?m)^/\* WARNING.*\n','',s); s=re.sub(r'(?m)^\s+__CheckForDebugger.*\n','',s)
    s=re.sub(r'  \w+ = [\w\s&]+;\n  for \(\w+ = 0x\w+; \w+ != 0; \w+ = \w+ \+ -1\) \{\n(.*\n)+?  \}\n','',s,count=1)
    s=re.sub(r'(?m)^\s*(undefined\d?|int|uint|short|char|float|bool|double|byte|ushort|ulonglong|longlong|undefined4) [\*\w \[\]]+;\n','',s)
    return re.sub(r'\n\s*\n+','\n',s).replace('thunk_FUN_00','f_').replace('undefined4 *','u32 *')
for q in sys.argv[2:]:
    for a in sorted(F):
        if (re.fullmatch('[0-9a-f]{6}',q) and a==int(q,16)) or (not re.fullmatch('[0-9a-f]{6}',q) and q in F[a]): print('//',hex(a)); print(clean(F[a]))
