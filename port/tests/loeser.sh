#!/usr/bin/env bash
# one place at a time, everything in one overview: ort.sh.  This one builds the solver: can every map be finished? loeser <data> [map] [v]; with arguments it runs a series over several processes as well:
#   loeser.sh                                    build only
#   loeser.sh serie <n> [from] [processes]       n maps of the builder solved and replayed; reports unsolved ones and those that can only be solved swimming
#   loeser.sh siegel <n> [from] [processes]      every lock of n maps opened by hand in turn: does the way out or a treasure hang on it?
#                                                (loeser <data> siegel kaputt <code>: does this test notice a lock that is open already?)
#   loeser.sh spielen <n> [from] [processes]     n maps of every place played by four people with real monsters (durchspielen.c), one line per place; what the maps of the
#                                                original reach is in the head of durchspielen.c
#   The full text of every process stays in build-…/serie-<name>-<k>.txt until the next run.
# OUT=<name> builds under another name (several people at work), DATEN=<folder> other game data, LIM=<n> gives up a map earlier or later
cd "$(dirname "$0")/.."
if [ -d /c/msys64 ]; then export PATH=/c/msys64/ucrt64/bin:$PATH; O=build-win; X=.exe; CC=gcc; Z="-l:libz.a"
else O=build-$(uname -s | tr 'A-Z' 'a-z' | sed 's/darwin/mac/'); X=; CC="${CC:-cc}"; Z="-lz"; fi
mkdir -p $O; E=$O/${OUT:-loeser$X}
SRC=loeser; [ "$1" = spielen ] && SRC=durchspielen && E=$O/${OUT:-durchspielen$X}
$CC -O2 -std=gnu11 -w tests/$SRC.c src/data.c src/text.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/items.c src/sound.c $Z -lm -o $E || exit 1
[ $# = 0 ] && exit 0
MODE=$1; N=${2:-100}; FROM=${3:-0}; P=${4:-6}; D=${DATEN:-../bin/hd}; T=$O/serie-$(basename "$E" .exe)
[ $P -gt 16 ] && P=16
for ((k = 0; k < 16; k++)); do : > "$T-$k.txt"; done
case $MODE in serie) A="zufall";; siegel) A="siegel zufall";; spielen) A="ort";; *) echo "serie, siegel oder spielen"; exit 1;; esac
S=$(( (N + P - 1) / P )); START=$SECONDS
for ((k = 0; k < P; k++)); do
  if [ $MODE = spielen ]; then
    L=; for ((p = k; p < 15; p += P)); do L=$L,$p; done; [ -z "$L" ] && break
    "./$E" "$D" ort "${L#,}" $N $FROM > "$T-$k.txt" 2>&1 & continue
  fi
  a=$((k * S)); n=$((N - a < S ? N - a : S)); [ $n -le 0 ] && break
  "./$E" "$D" $A $n $((FROM + a)) > "$T-$k.txt" 2>&1 &
done
wait
if [ $MODE = serie ]; then
  grep -hE "KEINE LOESUNG|abgebrochen|NUR SCHWIMMEND|NICHT bis|scheitert|nicht gebaut|weicht ab" "$T"-*.txt
  echo "$(cat "$T"-*.txt | grep -cE ': (geloest|KEINE LOESUNG|abgebrochen)') Karten: ungeloest $(cat "$T"-*.txt | grep -cE 'KEINE LOESUNG|abgebrochen|nicht gebaut'), nur schwimmend $(cat "$T"-*.txt | grep -c 'NUR SCHWIMMEND'), nicht nachgespielt $(cat "$T"-*.txt | grep -c 'NICHT bis'), mit Kisten $(cat "$T"-*.txt | grep -c 'mit Kisten'), $((SECONDS - START)) s"
  B=$(cat "$T"-*.txt | grep -cE "KEINE LOESUNG|abgebrochen|NUR SCHWIMMEND|NICHT bis|nicht gebaut")
elif [ $MODE = spielen ]; then
  grep -hE ": nicht  |ZURUECKGESETZT|KEINE LOESUNG|Grenze|nicht gebaut" "$T"-*.txt
  grep -hE "^Ort +[0-9]+ " "$T"-*.txt | sort -s -k2,2n
  for m in orig leicht; do grep -hE "^Ort +[0-9]+ .*$m " "$T"-*.txt | sed "s/.*$m *//; s/[(%),]//g" | awk -v m=$m '{ k += $1; l += $3; g += $6; d += $9 * $3; t += $11 * $3; s += $13 * $3 } END { if (l) printf "zusammen %-6s %d Karten, %d Laeufe: geschafft %d %%, draussen %.1f, Tote %.1f, Schaden %.1f Leben\n", m, k, l, 100 * g / l, d / l, t / l, s / l }'; done
  echo "$((SECONDS - START)) s"; B=$(cat "$T"-*.txt | grep -cE "KEINE LOESUNG|Grenze|nicht gebaut")
else
  grep -hE "UMGANGEN|UNNUETZ|UNKLAR|WIDERSPRUCH|KEINE? (TUER|SCHLUESSEL|SCHLOSS|LOESUNG)|NUR SCHWIMMEND|abgebrochen|nicht gebaut" "$T"-*.txt
  echo "$(cat "$T"-*.txt | awk '/^Siegel:/ { k += $2; f += $4; s += $7; n += $9; t += $11; a += $13; g += $15; u += $17 } END { print k " Karten, " f " mit Fehlern; " s " Schloesser: " n " noetig, " t " Schatz, " a " Abkuerzung, " g " umgangen, " u " unklar" }'), $((SECONDS - START)) s"
  B=$(cat "$T"-*.txt | awk '/^Siegel:/ { f += $4 } END { print f + 0 }')
fi
[ "$B" = 0 ]
