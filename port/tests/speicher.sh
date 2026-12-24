#!/usr/bin/env bash
# Speicherpruefung und Vergleich PC / Linux / Mac fuer den Kartenbaukasten (vom PC aus):  bash port/tests/speicher.sh [Karten=400]
# Linux (WSL "fabrik"): AddressSanitizer + UBSan, Mac mini (ssh macmini): clang arm64, PC: gcc. Soll: keine Meldung, alle Pruefsummen gleich.
cd "$(dirname "$0")/../.."; export MSYS_NO_PATHCONV=1; N=${1:-400}; K=$((N / 8)); W="wsl.exe -d fabrik --"; T=port/build-win/speicher; mkdir -p $T
F="src/data.c src/text.c src/world.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c src/sound.c src/gen.c"
run() { echo "for k in 0 1 2 3 4 5 6 7; do (./ga \$D viele $K \$((k * $K)) s\$k.txt > s\$k.log 2>&1; echo \"Teil \$k Ende \$?\" >> s\$k.log) & done; wait; cat s?.txt > alle.txt; grep -hE 'Teil . Ende [1-9]' s?.log"; }
linux() { tar cf - port/src port/tests bin/hd | $W bash -c 'rm -rf /tmp/shgasan; mkdir -p /tmp/shgasan; cd /tmp/shgasan; tar xf -'
  tar cf - -C /c/msys64/ucrt64/include zlib.h zconf.h | $W bash -c 'cd /tmp/shgasan/port/src; tar xf -'
  { echo "cd /tmp/shgasan/port; D=../bin/hd; gcc -Isrc -g -O1 -std=gnu11 -w -fsanitize=address,undefined -fno-sanitize=alignment,shift tests/gentest.c $F -l:libz.so.1 -lm -o ga || exit 1"; run; echo "grep -hE 'runtime error|ERROR: Add' s?.log | sort | uniq -c | head -20"; } | $W bash -s > $T/linux.log 2>&1
  $W bash -c 'cat /tmp/shgasan/port/alle.txt; rm -rf /tmp/shgasan' > $T/linux.txt; }
mac() { tar czf - port/src port/tests | ssh -o BatchMode=yes macmini 'tar xzf - -C ~/dev/superhiredguns'
  { echo "mkdir -p ~/dev/superhiredguns/port/build-mac/sp; cd ~/dev/superhiredguns/port; cc -O2 -std=gnu11 -w tests/gentest.c $F -lz -lm -o build-mac/sp/ga; cd build-mac/sp; D=../../../privat/daten"; run; } | ssh -o BatchMode=yes macmini 'bash -s' > $T/mac.log 2>&1
  ssh -o BatchMode=yes macmini 'cat ~/dev/superhiredguns/port/build-mac/sp/alle.txt; rm -r ~/dev/superhiredguns/port/build-mac/sp' > $T/mac.txt; }
pc() { export PATH=/c/msys64/ucrt64/bin:$PATH; (cd port; gcc -O2 -std=gnu11 -w tests/gentest.c $F -l:libz.a -lm -o build-win/speicher/ga.exe); cd $T; { echo "D=../../../bin/hd"; run; } | bash -s > pc.log 2>&1; cp alle.txt pc.txt; rm -f s?.txt s?.log alle.txt; }
linux & mac & (pc) & wait
for s in linux mac pc; do echo "== $s: $(wc -l < $T/$s.txt) Karten"; cut -c1-200 $T/$s.log; done
for s in linux mac; do cmp $T/pc.txt $T/$s.txt && echo "$s = pc"; done; diff $T/pc.txt $T/mac.txt | grep '^<' | head -8
