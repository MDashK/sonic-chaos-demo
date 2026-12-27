"""Compare the dumps of the original and the port: layer 0 pixels, and .data words."""
import sys, os, struct, collections
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'win', 'out', 'test', sys.argv[1]); N = 0x107c68
to = [l.split() for l in open(R + '/o/trace.txt')]; tp = [l.split() for l in open(R + '/p/trace.txt')]
bad = [int(a[0]) for a, b in zip(to, tp) if a[1] != b[1]]
print(sys.argv[1], 'frames', min(len(to), len(tp)), 'different images', len(bad), bad[:12], 'distinct', len({a[1] for a in to}))
blank = lambda b: b[:0x15e0] + bytes(0xd8000) + b[0x15e0 + 0xd8000:]      # the sprite queue: the port does not wipe it after drawing
diff = collections.OrderedDict()
for f in sorted(set(os.listdir(R + '/o')) & set(os.listdir(R + '/p'))):
    if not f.endswith('.bin'): continue
    a = open(R + '/o/' + f, 'rb').read(); b = open(R + '/p/' + f, 'rb').read()
    a, b = blank(a), blank(b); wa = struct.unpack('<%dI' % (N // 4), a[:N]); wb = struct.unpack('<%dI' % (N // 4), b[:N])
    for i, (x, y) in enumerate(zip(wa, wb)):
        if x != y: diff.setdefault(0x4a8000 + i * 4, []).append((int(f[1:6]), x, y))
ptr = lambda v: v == 0 or 0x10000 <= v < 0x7fffffff and not 0x3a000000 <= v < 0x4b000000
real = {k: v for k, v in diff.items() if not all(0x00100000 <= x < 0x7ffe0000 and 0x00100000 <= y < 0x7ffe0000 for _, x, y in v)}
KNOWN = {0x4a9380,0x4a9384,0x4a93a8,0x58fc48,0x58fc60,0x5afbc4,0x5afbe0,0x5afbec}      # CRT state (cookie, argc...), window events
real = {k: v for k, v in real.items() if k not in KNOWN and not 0x590024 <= k <= 0x590eb0}
print('  .data: %d words differ, %d after heap pointers and CRT state' % (len(diff), len(real)))
for k, v in list(real.items())[:40]: print('  %x' % k, len(v), 'first frame %d: %08x / %08x' % v[0], '(%g / %g)' % struct.unpack('<ff', struct.pack('<II', *v[0][1:])))
