#!/bin/bash
# Builds vita/sonicchaos.vpk. Run inside WSL:  bash vita/build.sh     (gen/ comes from tools/lift.py)
# Objects go to a folder of the Linux side (the project path has spaces and /mnt is slow); only changed files are rebuilt.
set -e
export VITASDK="${VITASDK:-$HOME/vitasdk-softfp}"; export PATH="$VITASDK/bin:$PATH"
cd "$(dirname "$0")/.."; B="${B:-$HOME/.cache/sonicchaos-vita}"; mkdir -p "$B/gen" "$B/src"
rsync -rc --delete --include='*.c' --include='*.h' --exclude='*' gen/ "$B/gen/"
rsync -rc --include='*.c' --include='*.h' --exclude='*' src/ "$B/src/"
cp vita/Makefile "$B/Makefile"
make -C "$B" -j"${JOBS:-3}" --no-print-directory X="$X" sonicchaos.elf
cd "$B"
# vita-elf-create needs ~4 KB free between the code and data segments
set -- $(arm-vita-eabi-readelf -lW sonicchaos.elf | awk '$1 == "LOAD" { print $3, $6 }' | head -2 | tr '\n' ' ')
if [ $# -ge 3 ] && [ $(( $3 - ($1 + $2) )) -lt 4096 ]; then echo "segments too close: add a few KB of code (see PAD in Makefile)"; exit 1; fi
arm-vita-eabi-size sonicchaos.elf
arm-vita-eabi-strip -g sonicchaos.elf -o s.elf
vita-elf-create s.elf s.velf >/dev/null
vita-make-fself -c s.velf eboot.bin
