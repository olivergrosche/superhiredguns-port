#!/usr/bin/env bash
# a malicious host against a guest: boese.sh <daten> [quelltext]    (see boeserhost.c; nothing opens a window or the network)
cd "$(dirname "$0")/.."; D="$1"; P="${2:-src}"; U="${U:-/c/msys64/ucrt64}"; mkdir -p build-win; export PATH="$U/bin:$PATH"; O=build-win/boeserhost.exe; bad=0
R=(); for f in gfx world gen monster orders gear block front touch items win sound data text import pick; do R+=("$P/$f.c"); done
gcc -O1 -g -std=gnu11 -w -fsanitize=bounds,null,integer-divide-by-zero,unreachable -fsanitize-undefined-trap-on-error -I"$P" -I"$U/include/SDL2" tests/boeserhost.c tests/boeserhost_netz.c "${R[@]}" -L"$U/lib" -lSDL2 -lopengl32 -lcomdlg32 -lole32 -lshell32 -luuid -l:libz.a -lm -o $O || exit 1
t() { timeout 300 ./$O "$D" "$@" > build-win/boese.txt 2>&1; if grep -q "ohne Absturz zu Ende" build-win/boese.txt; then echo "ok       $*"; else bad=$((bad + 1)); echo "FEHLER   $*: $(grep "ABSTURZ\|uebernommen\|gespiegelt\|allein\|init" build-win/boese.txt | head -1 | cut -c1-110)"; fi; }
t gut; for f in slide active win bagpos bagpos2 order kind pic fireframe shell ramp monmode karte; do for v in 100000000 -5; do t $f $v; done; done; t hand 200; t follow 219; t follow 100; t win 7; t ramp 6; t karte 5000000; for k in 1 2 3 4 5 6; do t kartencode $k; done          # the last: maps of the builder
for s in ${WUERFEL:-1 2 3 4 5 6}; do t wirr $s ${N:-2000}; done
s=0; for k in JQ5U6-4SUYH 22222-22222 26N3W-XEM7U; do s=$((s + 1)); t wirr $s ${N:-2000} $k; done
rm -f build-win/boese.txt; echo "$bad Fehler"; [ $bad = 0 ]
