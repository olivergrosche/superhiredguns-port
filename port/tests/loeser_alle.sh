#!/usr/bin/env bash
# is every map solvable? solver with walk-through (loeser) and the plans written by hand: loeser_alle.sh [output folder]
cd "$(dirname "$0")/.."; O=${1:-build-win/loesungen}; mkdir -p "$O"; rm -f "$O"/k*.txt
for p in 08 11 14 15 19 20; do ./build-win/loeser.exe ../orig/hd plan tests/karte$p.plan | tail -1; done
(ST=0 PH=0 BIS=1 LIM=40000 timeout 900 ./build-win/loeser.exe ../orig/hd 10 > "$O/k10.txt" 2>&1) &
for m in 1 2 3 4 5 6 7 9 12 17 18 21 25 28 29 33 34 35 37 38 39 41 42 43 44 45 46 47; do (LIM=${LIM:-6000} timeout ${ZEIT:-900} ./build-win/loeser.exe ../orig/hd $m > "$O/k$m.txt" 2>&1) & while [ $(jobs -r | wc -l) -ge 14 ]; do sleep 1; done; done; wait
for m in 1 2 3 4 5 6 7 9 10 12 17 18 21 25 28 29 33 34 35 37 38 39 41 42 43 44 45 46 47; do grep -h "nachgespielt" "$O/k$m.txt" || echo "Karte $m: keine Loesung in der Zeit"; grep -h "Nachspielen" "$O/k$m.txt"; done
