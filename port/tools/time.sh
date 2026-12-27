#!/bin/bash
# tools/time.sh name ...    time of the game code (no drawing) per frame on this PC, three runs, best of each. On the console, from the
# first log: about 3 ms + 78 times this.
cd "$(dirname "$0")/.."; P="$PWD"
one() { D="win/out/test/$1"; mkdir -p "$D/a"; cp ../cd/save.scs "$D/port/cd/"; cp win/out/sonicchaos.exe "$D/port/time.exe"
  for i in 1 2 3; do (cd "$D/port"; SC_REAL=2 SC_OUT="$(cygpath -m "$P/$D/a")" SC_SCRIPT="$(cygpath -m "$P/tools/scripts/$1.txt")" SC_FRAMES=4200 SC_EVERY=0 SC_NODRAW=1 SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 30 ./time.exe; mv ../a/perf.txt ../a/perf$i.txt); done; rm "$D/port/time.exe"; }
for a in "$@"; do one "$a"; done
python - "$@" <<'P'
import sys, numpy as np
for n in sys.argv[1:]:
    w = np.min([np.loadtxt('win/out/test/%s/a/perf%d.txt' % (n, i))[1400:, 1] for i in (1, 2, 3)], axis=0)
    print('%-6s avg %.3f  p50 %.3f  p99 %.3f ms   -> console about %.1f ms, p99 %.1f' % (n, w.mean(), np.median(w), np.percentile(w, 99), 2.9 + 78 * w.mean(), 2.9 + 78 * np.percentile(w, 99)))
P
