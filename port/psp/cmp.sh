#!/bin/bash
# psp/cmp.sh name:frames:every:from ...     (up to 3) the PC build and the PSP one (test bench, in PPSSPP) side by side: the game's memory and pictures compared
cd "$(dirname "$0")/.."; i=0
(PORTONLY=1 TMO=70 bash tools/bench.sh "$@" 2>&1 | grep "exit [^0]") &
for a in "$@"; do IFS=: read -r n fr ev from <<<"$a"; i=$((i+1)); (I=$i SECS=${SECS:-70} python psp/run.py $n $fr $ev $from > win/out/psp_$n.txt 2>&1) & done; wait
for a in "$@"; do IFS=: read -r n x <<<"$a"; (o=$(head -1 win/out/psp_$n.txt; grep -v "already freed\|finished after\|FILESYS\|SCEIO\|^$\|Sonic Chaos port\|LOADER" win/out/psp_$n.txt | grep -v "player\|follows" | head -${L:-6}; python psp/cmp.py $n | grep -v "^5afb"); echo "$o") & done; wait
