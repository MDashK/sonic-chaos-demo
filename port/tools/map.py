import re,sys
s=open('win/out/ref/out.c',errors='replace').read()
F=re.split(r'\n(?=// [0-9a-f]{8}\n)',s); D={f[3:11]:f for f in F}
lo,hi=sys.argv[1],sys.argv[2]
for f in F:
    a=f[3:11]
    if lo<=a<=hi: print(a,len(f),'calls',' '.join(sorted(set(re.findall(r'FUN_00(\w{6})\(',f))-{a[2:]}))[:230])
