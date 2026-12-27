#!/bin/bash
# tools/prof.sh name [n]    where the game code of a test spends its time on this PC (frames 1400 to 4200, no drawing)
cd "$(dirname "$0")/.."; P="$PWD"; D="win/out/test/$1"; cp ../cd/save.scs "$D/port/cd/"; cp win/out/sonicchaos.exe "$D/port/prof.exe"; cp win/out/sonicchaos.pdb "$D/port/"
(cd "$D/port"; SC_PROF=1400 SC_REAL=2 SC_OUT="$(cygpath -m "$P/$D/a")" SC_SCRIPT="$(cygpath -m "$P/tools/scripts/$1.txt")" SC_FRAMES=4200 SC_EVERY=0 SC_NODRAW=1 SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 50 ./prof.exe; grep -A${2:-45} samples log.txt; rm prof.exe) | paste - - - -
