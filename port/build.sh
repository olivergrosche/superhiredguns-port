#!/usr/bin/env bash
# Windows build with MSYS2 UCRT64 gcc + SDL2 (C:\msys64\ucrt64). Output: build-win/SuperHiredGuns.exe
set -euo pipefail
OUT="${OUT:-SuperHiredGuns.exe}"
cd "$(dirname "$0")"
U=/c/msys64/ucrt64
mkdir -p build-win
py -3 -I embed.py
I="${HG_ICO:-app.ico}"; ICO=(); [ -f "win/$I" ] && ICO=(-DAPPICON=\"$I\")      # the symbol of the program, if there is one
(cd win && PATH="$U/bin:$PATH" "$U/bin/windres" "${ICO[@]}" app.rc -O coff -o ../build-win/app.res.o)
export PATH="$U/bin:$PATH"; W="-Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-unused-const-variable -Wno-misleading-indentation"; O="build-win/o-${OUT%.exe}"; P=(); mkdir -p "$O"; rm -f "$O"/*.o
for f in main gfx world gen monster orders gear block front touch items win sound data text import start net wan sync pick; do gcc -c -O2 -std=gnu11 $W -I"$U/include/SDL2" -DSDL_MAIN_HANDLED "src/$f.c" -o "$O/$f.o" & P+=("$O/$f.o"); done; wait
for o in "${P[@]}"; do [ -f "$o" ] || { echo "NICHT GEBAUT: $o"; exit 1; }; done
gcc "${P[@]}" build-win/app.res.o -L"$U/lib" -lSDL2 -lopengl32 -lcomdlg32 -lws2_32 -lwinhttp -l:libz.a ${CONSOLE--mwindows} -lm -o "build-win/$OUT"; rm -f "$O"/*.o; rmdir "$O"
for d in SDL2.dll SDL3.dll libiconv-2.dll; do [ -f "$U/bin/$d" ] && cp -u "$U/bin/$d" build-win/; done
cp -u ../waffen/waffen_rechts.dat build-win/
echo "built build-win/$OUT"
