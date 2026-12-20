#!/usr/bin/env bash
# builds the solver: can every map be finished? loeser <data> [map] [v]
cd "$(dirname "$0")/.."; export PATH=/c/msys64/ucrt64/bin:$PATH; mkdir -p build-win
gcc -O2 -std=gnu11 -w tests/loeser.c src/data.c src/text.c src/world.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c src/sound.c -l:libz.a -lm -o build-win/loeser.exe
