#!/bin/bash
# tools/check.sh name:frames ...    run scripts on win/out/check.exe; prints the invalid accesses
cd "$(dirname "$0")/.."; P="$PWD"
one() { IFS=: read -r n fr <<<"$1"; D=win/out/test/$n; mkdir -p $D/a; [ -d $D/port/cd ] || { mkdir -p $D/port; cp -r ../cd ../*.dll $D/port/; }; cp ../cd/save.scs $D/port/cd/; cp win/out/check.exe $D/port/
  (cd $D/port; rm -f log.txt; SC_OUT="$(cygpath -m "$P/$D/a")" SC_SCRIPT="$(cygpath -m "$P/tools/scripts/$n.txt")" SC_FRAMES=$fr SC_EVERY=0 SC_NODRAW=1 SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout ${TMO:-55} ./check.exe; echo "== $n exit $? $(wc -l < ../a/trace.txt) frames"; tail -n +2 log.txt | head -${LINES_:-25}); }
for a in "$@"; do one "$a" > win/out/test/chk_${a%%:*}.txt 2>&1 & done; wait; cat win/out/test/chk_*.txt; rm win/out/test/chk_*.txt
