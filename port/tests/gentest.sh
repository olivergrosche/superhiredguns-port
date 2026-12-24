#!/usr/bin/env bash
# authors of a place use ort.sh <place>; this one builds all tests of the map builder: gentest (orte = measures of every place, mass = of single maps, kaputt = does every check notice damage), loeser and
# durchspielen (loeser.sh serie|siegel|spielen runs them over several processes) and worldtest with the builder (KARTE=<code>)
# PC: MinGW from msys64 as the other tests; Mac and Linux: the compiler there (clang or cc), into build-mac / build-linux
cd "$(dirname "$0")/.."
S="src/data.c src/text.c src/world.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c src/sound.c src/gen.c"
if [ -d /c/msys64 ]; then
  export PATH=/c/msys64/ucrt64/bin:$PATH; O=build-win; X=.exe; CC="gcc"; Z="-l:libz.a"
else
  O=build-$(uname -s | tr 'A-Z' 'a-z' | sed 's/darwin/mac/'); X=; CC="${CC:-cc}"; Z="-lz"
fi
mkdir -p $O
set -e
$CC -O2 -std=gnu11 -w ${ARCH:+-arch $ARCH} tests/gentest.c $S $Z -lm -o $O/gentest$X
$CC -O2 -std=gnu11 -w ${ARCH:+-arch $ARCH} tests/loeser.c $S $Z -lm -o $O/loeser$X
$CC -O2 -std=gnu11 -w ${ARCH:+-arch $ARCH} tests/durchspielen.c $S $Z -lm -o $O/durchspielen$X
$CC -O2 -std=gnu11 -w ${ARCH:+-arch $ARCH} -DWORLDTEST $S $Z -lm -o $O/worldtest$X
echo "gebaut: $O/gentest$X $O/loeser$X $O/durchspielen$X $O/worldtest$X"
