import sys, numpy as np
for f in sys.argv[1:]:
    a = np.loadtxt(f); g = a[a[:, 0] > 1300]; x = g[:, 1]; print(f, 'level: work avg %.2f p50 %.2f p99 %.2f max %.2f ms' % (x.mean(), np.median(x), np.percentile(x, 99), x.max()), '| frame avg %.2f' % g[:, 2].mean())
