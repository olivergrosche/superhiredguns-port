#!/usr/bin/env bash
# Builds the packages without game files: release.sh <version>  -> out/release/SuperHiredGuns-<version>-windows-x64.zip and ...-android-arm64.apk
set -euo pipefail
cd "$(dirname "$0")/.."; V="$1"; O="out/release"; N="SuperHiredGuns"; mkdir -p "$O"
[ -f public/icon.png ] || { echo "public/icon.png fehlt: das private Symbol darf nicht mit hinaus"; exit 1; }
bash port/build.sh; HG_BUNDLE= HG_PACKAGE= HG_ID=io.github.olivergrosche.superhiredguns HG_ICON="$PWD/public/icon.png" bash port/android/build-apk.sh; cp port/android/out/superhiredguns.apk "$O/$N-$V-android-arm64.apk"
py -3 -I - "$V" <<'PY'
import sys, zipfile
v = sys.argv[1]; n = 'SuperHiredGuns'
with zipfile.ZipFile(f'out/release/{n}-{v}-windows-x64.zip', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in ('SuperHiredGuns.exe', 'SDL2.dll', 'SDL3.dll', 'libiconv-2.dll', 'waffen_rechts.dat'): z.write('port/build-win/' + f, f'{n}/{f}')
    for f in ('README.md', 'LICENSE', 'THIRD-PARTY.md'): z.write('public/' + f, f'{n}/{f}')
PY
ls -l "$O"
