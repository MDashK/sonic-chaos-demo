#!/bin/bash
# Builds psp/out/EBOOT.PBP. Run inside WSL:  bash psp/build.sh      with the test bench: X=-DBENCH bash psp/build.sh, which goes to psp/out/bench
# Objects go to a folder of the Linux side (the project path has spaces and /mnt is slow); only changed files are rebuilt.
set -e
export PSPDEV="${PSPDEV:-$HOME/pspdev}"; export PATH="$PSPDEV/bin:$PATH"
cd "$(dirname "$0")/.."; R="$PWD"; O=psp/out; N=sonicchaos-psp; [ -n "$X" ] && { O=psp/out/bench; N=$N-bench; }
B="${B:-$HOME/.cache/$N}"; mkdir -p "$B/gen" "$B/src" "$B/psp/src" "$O"
rsync -rc --delete --include='*.c' --include='*.h' --exclude='*' gen/ "$B/gen/"
rsync -rc --include='*.c' --include='*.h' --exclude='*' src/ "$B/src/"
rsync -rc --include='*.c' --include='*.h' --exclude='*' psp/src/ "$B/psp/src/"
cp psp/Makefile "$B/Makefile"; [ "$(cat "$B/flags" 2>/dev/null)" = "$X" ] || echo "$X" > "$B/flags"
make -C "$B" -j"${JOBS:-3}" --no-print-directory X="$X" sonicchaos.elf
cd "$B"; psp-size sonicchaos.elf; psp-strip sonicchaos.elf -o s.elf
mksfoex -d MEMSIZE=1 -s APP_VER=01.06 "Sonic Chaos" param.sfo
I="$R/psp/icons/ICON0.PNG"; [ -f "$I" ] || I=NULL; G="$R/psp/icons/PIC1.PNG"; [ -f "$G" ] || G=NULL
pack-pbp "$R/$O/EBOOT.PBP" param.sfo "$I" NULL NULL "$G" NULL s.elf NULL >/dev/null
cp sonicchaos.elf "$R/$O/"; ls -la --time-style=long-iso "$R/$O/EBOOT.PBP"
