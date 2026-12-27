"""Names for the addresses of a crash of the Xbox 360 version: python x360/sym.py <default.elf> <log.txt>      or addresses instead of the log
The elf is the one kept with the same version in x360/elf (gunzip it first or not, both work)."""
import bisect, gzip, os, re, struct, sys
def symbols(p):
    e = open(p, 'rb').read(); e = gzip.decompress(e) if e[:2] == b'\x1f\x8b' else e
    if e[4] == 2: off, = struct.unpack('>Q', e[0x28:0x30]); size, n = struct.unpack('>HH', e[0x3a:0x3e]); S = [struct.unpack('>IIQQQQIIQQ', e[off + i * size:off + i * size + 64]) for i in range(n)]
    else: off, = struct.unpack('>I', e[0x20:0x24]); size, n = struct.unpack('>HH', e[0x2e:0x32]); S = [struct.unpack('>10I', e[off + i * size:off + i * size + 40]) for i in range(n)]
    o = []
    for s in S:
        if s[1] != 2: continue
        names = S[s[6]][4]
        for k in range(s[4], s[4] + s[5], s[9]):
            if e[4] == 2: nm, inf, _, sec, v, z = struct.unpack('>IBBHQQ', e[k:k + 24])
            else: nm, v, z, inf, _, sec = struct.unpack('>IIIBBH', e[k:k + 16])
            if inf & 15 == 2 and sec: q = names + nm; o.append((v & 0xffffffff, z, e[q:e.index(b'\0', q)].decode()))
    return sorted(o)
def name(T, a):
    i = bisect.bisect_right(T, (a, 1 << 60, '')) - 1
    if i < 0 or a >= T[i][0] + max(T[i][1], 4): return '%08x ?' % a
    m = re.match(r'_ZL?(\d+)(.*)', T[i][2]); return '%08x %s+%x' % (a, m[2][:int(m[1])] if m else T[i][2], a - T[i][0])
if __name__ == '__main__':
    T = symbols(sys.argv[1])
    if os.path.exists(sys.argv[2]):
        for l in open(sys.argv[2], errors='replace'):
            if 'CRASH' in l or 'TRAP' in l: print(l.strip()); [print('   ', name(T, int(a, 16))) for a in re.findall(r'\b8[2-9a-f][0-9a-f]{6}\b', l)]
    else:
        for a in sys.argv[2:]: print(name(T, int(a, 16)))
