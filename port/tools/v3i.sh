#!/bin/bash
# after vita/build.sh + package.sh: put the vpk in Vita3K
A="$APPDATA/Vita3K/Vita3K/ux0/app/SCHAOS001"; cd "$(dirname "$0")/.."; mkdir -p "$A"; python -c "
import zipfile,sys; zipfile.ZipFile('vita/sonicchaos.vpk').extractall(sys.argv[1])" "$A"
