#!/bin/bash
# psp/sim.sh name:frames[:first][:lines] ...     in WSL: what each frame costs on a real PSP (see sim.c), for the test bench build (X=-DBENCH bash psp/build.sh)
# Taken for true: 60 cycles for each miss of a cache, 80 with a line to write back; the memory answers a read in some 0.2 us
cd "$(dirname "$0")/.."; P="$PWD"; B=$HOME/.cache/sonicchaos-psp-sim; mkdir -p $B; E="${ELF:-psp/out/bench/sonicchaos.elf}"
gcc -O2 -w -o $B/sim.new psp/sim.c -lm || exit 1; mv $B/sim.new $B/sim; cp "$E" $B/game.elf
one() { IFS=: read -r n fr from ln <<<"$1"; D=$B/$n; rm -rf $D; mkdir -p $D/user/out $D/user/cd; ln -s "$P/psp/out/data.bin" $D/data.bin; cp ../cd/save.scs $D/user/cd/; cp tools/scripts/$n.txt $D/user/script.txt
  printf 'SC_OUT=user/out\nSC_SCRIPT=user/script.txt\nSC_FRAMES=%s\nSC_EVERY=0\nSC_REAL=2\n' $fr > $D/user/bench.txt
  timeout ${TMO:-110} $B/sim $B/game.elf $D ${from:-1400} ${ln:-40} > $D/out.txt 2>&1; mkdir -p win/out/psp; cp $D/out.txt win/out/psp/sim_$n.txt; cp $D/user/out/perf.txt win/out/psp/sim_$n.perf 2>/dev/null
  echo "=== $n"; grep "frames:" $D/out.txt || tail -5 $D/out.txt; awk -v f=${from:-1400} '$1>f{print $2}' $D/user/out/perf.txt 2>/dev/null | sort -g | awk '{a[NR]=$1} END{if(NR) printf "ms: median %s, 90%% %s, 99%% %s, most %s\n",a[int(NR/2)],a[int(NR*.9)],a[int(NR*.99)],a[NR]}'; }
for a in "$@"; do one "$a" & done; wait
