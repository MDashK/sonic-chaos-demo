#!/bin/bash
# tools/v3k.sh scenario frames every from [real]    runs the installed app in Vita3K with recorded input; output in win/out/v3k/<scenario>
cd "$(dirname "$0")/.."; U="$APPDATA/Vita3K/Vita3K/ux0/data/sonicchaos"; O=win/out/v3k/$1; mkdir -p "$O" "$U/b"; rm -f "$U"/b/* "$U/log.txt" "$O"/*
[ -n "$1" ] && { cp tools/scripts/$1.txt "$U/script.txt"
  printf 'SC_OUT=ux0:data/sonicchaos/b\nSC_SCRIPT=ux0:data/sonicchaos/script.txt\nSC_FRAMES=%s\nSC_EVERY=%s\nSC_FROM=%s\nSC_REAL=%s\n' "$2" "$3" "$4" "${5:-0}" > "$U/bench.txt"; }
cd /e/vita3k; timeout ${TMO:-90} ./Vita3K.exe --frontend sdl -r SCHAOS001 > "$OLDPWD/$O/v3k.txt" 2>&1; echo "vita3k exit $?"; cd "$OLDPWD"
rm -f "$U/bench.txt" "$U/script.txt"; mv "$U"/b/* "$O/" 2>/dev/null; cp "$U/log.txt" "$O/"; tail -5 "$O/log.txt"; ls "$O" | wc -l
