#!/bin/bash
# tools/bench.sh name:frames:every[:from] ...   original and port side by side, same input, headless; scripts in tools/scripts/<name>.txt
cd "$(dirname "$0")/.."; P="$PWD"; T=win/out/test
one() { IFS=: read -r n fr ev from <<<"$1"; D=$T/$n
  for d in orig port; do [ -d $D/$d/cd ] || { mkdir -p $D/$d; cp -r ../cd $D/$d/; cp ../*.dll $D/$d/; }; cp ../cd/save.scs $D/$d/cd/; done
  if [ ! -f $D/orig/SDL2_real.dll ]; then cp "../Sonic Chaos.exe" $D/orig/orig.exe; mv $D/orig/SDL2.dll $D/orig/SDL2_real.dll; fi
  cp win/out/proxy/SDL2.dll $D/orig/; cp win/out/sonicchaos.exe $D/port/; mkdir -p $D/o $D/p; rm -f $D/p/*; [ -n "$PORTONLY" ] || rm -f $D/o/*
  export SC_SCRIPT="$(cygpath -m "$P/tools/scripts/$n.txt")" SC_FRAMES=$fr SC_EVERY=$ev SC_FROM=${from:-0} SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
  [ -z "$PORTONLY" ] && (cd $D/orig; SC_OUT="$(cygpath -m "$P/$D/o")" timeout ${TMO:-55} ./orig.exe; echo "$n orig exit $?") &
  (cd $D/port; rm -f log.txt; SC_OUT="$(cygpath -m "$P/$D/p")" timeout ${TMO:-55} ./sonicchaos.exe; echo "$n port exit $?"; tail -n +2 log.txt | head -20) & wait; }
for a in "$@"; do one "$a" & done; wait
