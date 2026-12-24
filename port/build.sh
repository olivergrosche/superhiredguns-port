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
PATH="$U/bin:$PATH" "$U/bin/gcc" -O2 -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-unused-const-variable -Wno-misleading-indentation \
  -I"$U/include/SDL2" -DSDL_MAIN_HANDLED src/main.c src/gfx.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/front.c src/touch.c src/items.c src/win.c src/sound.c src/data.c src/text.c src/import.c src/net.c src/wan.c src/sync.c src/pick.c build-win/app.res.o \
  -L"$U/lib" -lSDL2 -lopengl32 -lcomdlg32 -lws2_32 -lwinhttp -l:libz.a ${CONSOLE--mwindows} -lm -o "build-win/$OUT"
for d in SDL2.dll SDL3.dll libiconv-2.dll; do [ -f "$U/bin/$d" ] && cp -u "$U/bin/$d" build-win/; done
cp -u ../waffen/waffen_rechts.dat build-win/
echo "built build-win/$OUT"
