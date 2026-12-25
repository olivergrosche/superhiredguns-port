#!/usr/bin/env bash
# tests: soundtest (needs Musashi, here from dev/reddoor, else MUSASHI=<folder>) and worldtest
cd "$(dirname "$0")/.."; export PATH=/c/msys64/ucrt64/bin:$PATH; M=${MUSASHI:-$HOME/dev/reddoor/third_party/musashi}; mkdir -p build-win
gcc -O2 -std=gnu11 -w -I$M -I$M/softfloat tests/soundtest.c src/sound.c src/data.c src/text.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c $M/m68kcpu.c $M/m68kops.c $M/softfloat/softfloat.c -l:libz.a -lm -o build-win/soundtest.exe
gcc -O2 -std=gnu11 -w -DWORLDTEST src/data.c src/text.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c src/sound.c -l:libz.a -lm -o build-win/worldtest.exe
gcc -O2 -std=gnu11 -w -I$M -I$M/softfloat tests/viewtest.c src/data.c src/text.c $M/m68kcpu.c $M/m68kops.c $M/softfloat/softfloat.c -l:libz.a -lm -o build-win/viewtest.exe
gcc -O2 -std=gnu11 -w -I$M -I$M/softfloat tests/montest.c src/data.c src/text.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c src/sound.c $M/m68kcpu.c $M/m68kops.c $M/softfloat/softfloat.c -l:libz.a -lm -o build-win/montest.exe
gcc -O2 -std=gnu11 -w -Isrc tests/sturz.c src/data.c src/text.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c src/sound.c -l:libz.a -lm -o build-win/sturz.exe
