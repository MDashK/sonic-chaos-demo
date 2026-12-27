#!/bin/bash
# vita/build.sh + this = vita/sonicchaos.vpk, game data included. Run inside WSL.
set -e
export VITASDK="${VITASDK:-$HOME/vitasdk-softfp}"; export PATH="$VITASDK/bin:$PATH"
cd "$(dirname "$0")"; V="$PWD"; B="${B:-$HOME/.cache/sonicchaos-vita}"; TITLE_ID=SCHAOS001
rm -rf "$B/pkg"; mkdir -p "$B/pkg"
rsync -r --exclude='*.exe' --exclude='*.tsx' --exclude='*.tmx' --exclude='temp?.png' ../../cd "$B/pkg/"
cp -r sce_sys "$B/pkg/"; cd "$B"
vita-mksfoex -s TITLE_ID=$TITLE_ID -s APP_VER=01.06 "Sonic Chaos" param.sfo
args=(); while IFS= read -r f; do args+=(-a "pkg/$f=$f"); done < <(cd pkg && find . -type f | sed 's#^\./##')
vita-pack-vpk -s param.sfo -b eboot.bin "${args[@]}" "$V/sonicchaos.vpk" >/dev/null
ls -la "$V/sonicchaos.vpk"
