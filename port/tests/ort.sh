#!/usr/bin/env bash
# Everything about one place in one go, for whoever is building it:   bash port/tests/ort.sh <place 0..14> [n]
#   builds the kit with this place only, measures and solves n maps (default 40), tries every lock of n/2, plays n/4 with four people and real monsters.
#   Short verdicts, bad maps with their codes; everything in full: port/build-win/ort-<place>/*.txt; one picture sheet of a map: tools/kartenbogen.py
#   Eleven of these may run side by side: programs and texts of every place in a folder of their own, shared objects built once.
#   KERN=<folder> takes gen.c, gen.h and gen/ from there (a copy of the kit that nobody is changing); DATEN=<folder> other game data; ALLES=1 all places instead of -DGEN_NUR; ZEIT=<s> limit
#   Exit 1 only for FEHLER. UNKLAR = the search gave up, no judgement; ZUSCHWER and ZULEICHT compare with the maps of the original (head of durchspielen.c).
#   0 ranger 1 insel 2 burg 3 tempel 4 schlucht 5 bunker 6 reaktor 7 festung 8 tiefbau 9 brut 10 schiff 11 gruft 12 hafen 13 hangar 14 fracht
ME=$(cd "$(dirname "$0")" && pwd)/ort.sh; cd "$(dirname "$0")/.." || exit 2
NAMES=(ranger insel burg tempel schlucht bunker reaktor festung tiefbau brut schiff gruft hafen hangar fracht); T0=$SECONDS
case "$1" in [0-9]|1[0-4]) P=$1;; *) for ((i = 0; i < 15; i++)); do [ "${NAMES[i]}" = "$1" ] && P=$i; done;; esac
[ -z "$P" ] && { sed -n '2,9s/^# *//p' "$ME"; exit 2; }
NAME=${NAMES[P]}; N=${2:-40}; LIMIT=${ZEIT:-85}; D=${DATEN:-../bin/hd}; [ "$N" -gt 200 ] && N=200
if [ -d /c/msys64 ]; then export PATH=/c/msys64/ucrt64/bin:$PATH; O=build-win; X=.exe; CC=gcc; Z="-l:libz.a"
else O=build-$(uname -s | tr 'A-Z' 'a-z' | sed 's/darwin/mac/'); X=; CC="${CC:-cc}"; Z="-lz"; fi
K=${KERN:-src}; S=$O/ort-obj${KERN:+-$(cat "$K/gen.h" src/hg.h | cksum | cut -d' ' -f1)}; W=
for e in "" -b -c -d -e -f; do                                  # the same place twice at the same time: the second one gets a folder of its own
  T=$O/ort-$P${KERN:+-kern}$e; mkdir -p $T; [ -f $T/laeuft ] && kill -0 "$(cat $T/laeuft)" 2>/dev/null && continue
  echo $$ > $T/laeuft; sleep .2; [ "$(cat $T/laeuft 2>/dev/null)" = $$ ] && { W=$T; break; }
done
[ -z "$W" ] && { echo "Ort $P wird schon sechsmal gleichzeitig geprueft"; exit 2; }; trap 'rm -f "$W/laeuft"' EXIT; mkdir -p $S; F="-O2 -std=gnu11 -w -Isrc"
[ -f "$K/gen/$NAME.c" ] || { echo "Ort $P hat noch keine Datei gen/$NAME.c: gemessen wird der Tempel an dieser Stelle"; WHICH=tempel; }
# objects that do not depend on the place: only what is older than its source; written aside and moved, so nobody reads half a file
obj() { local o=$S/$2.o; [ -f $o ] && [ $o -nt $1 ] && [ $o -nt src/hg.h ] && [ $o -nt "$K/gen.h" ] && [ $o -nt tests/loeser.c ] && [ $o -nt src/world.h ] && return 0
        $CC $F ${KERN:+-I"$K"} -c $1 -o $S/$2.$$.o || return 1; local k; for k in 1 2 3 4 5 6 7 8; do mv -f $S/$2.$$.o $o 2>/dev/null && return 0; sleep .3; done; rm -f $S/$2.$$.o; echo "$o ist gesperrt"; return 1; }
L="data text world monster orders gear block items sound"
( for s in world data text; do obj src/$s.c $s || exit 1; done ) & A1=$!
( for s in monster orders gear block items sound; do obj src/$s.c $s || exit 1; done; obj tests/gentest.c t-gentest ) & A2=$!
# the game itself with this place, for tools/kartenbogen.py (Windows only); in the background, a verdict does not wait for it to be compiled the first time
if [ $X ]; then Q=/c/msys64/ucrt64; ( for s in main gfx front; do F="$F -I$Q/include/SDL2 -DSDL_MAIN_HANDLED" obj src/$s.c $s || exit 1; done ) & A4=$!
  ( for s in touch win import net wan sync pick; do F="$F -I$Q/include/SDL2 -DSDL_MAIN_HANDLED" obj src/$s.c $s || exit 1; done ) & A5=$!; fi
( obj tests/loeser.c t-loeser && obj tests/durchspielen.c t-durchspielen ) & A3=$!
G=; [ -z "$ALLES" ] && G=-DGEN_NUR=${WHICH:-$NAME}
unset ALLES                                                     # the solver reads a variable of the same name and means something else by it
$CC $F ${KERN:+-I"$K"} $G -c "$K/gen.c" -o $W/gen.o > $W/bau.txt 2>&1; BAD=$?
wait $A1 && wait $A2 && wait $A3 || { echo "BAU      FEHLER  Pruefwerkzeuge oder Spielcode uebersetzen nicht"; exit 2; }
[ $BAD = 0 ] || { echo "BAU      FEHLER  gen/$NAME.c uebersetzt nicht:"; grep -E "error|undefined" $W/bau.txt | head -20; exit 2; }
OBJ=; for s in $L; do OBJ="$OBJ $S/$s.o"; done
for t in gentest loeser durchspielen; do $CC $S/t-$t.o $W/gen.o $OBJ $Z -lm -o $W/$t$X & done
GAME=$O/$(basename $W)-spiel$X; if [ $X ] && wait $A4 && wait $A5; then $CC $S/main.o $S/gfx.o $S/front.o $S/touch.o $S/win.o $S/import.o $S/net.o $S/wan.o $S/sync.o $S/pick.o $W/gen.o $OBJ -L$Q/lib -lSDL2 -lopengl32 -lcomdlg32 -lws2_32 -lwinhttp $Z -mwindows -lm -o $GAME; fi
wait
[ -f $W/durchspielen$X ] || { echo "BAU      FEHLER  Programme nicht gebunden (laeuft noch ein alter Lauf dieses Ortes?)"; exit 2; }
C=($(./$W/gentest$X "$D" liste $P $N | tr -d '\r')); 
./$W/gentest$X "$D" ort $P $N > $W/mass.txt 2>&1; tr -d '\r' < $W/mass.txt > $W/m.txt
for c in $(sed -n 's/^ *\([0-9A-Z]*-[0-9A-Z]*\): nicht gebaut.*/\1/p' $W/m.txt); do R=(); for q in "${C[@]}"; do [ $q = $c ] || R+=($q); done; C=("${R[@]}"); done      # those are judged already
NL=${#C[@]}; NS=$(( (NL + 1) / 2 )); NP=$(( (NL + 3) / 4 ))
echo "== Ort $P: $NAME, $N Karten (Bau $((SECONDS - T0)) s)"; grep "nicht gebaut" $W/m.txt | sed "s/^ */         /" | head -6; grep -v "nicht gebaut" $W/m.txt
[ $NL = 0 ] && exit 1
rest() { local r=$((LIMIT - SECONDS + T0)); [ $r -lt 5 ] && r=5; echo $r; }
for f in loeser siegel1 siegel2 spiel1 spiel2 spiel3; do : > $W/$f.txt; done
half() { local f=$1 o=$2 n=$3 i; R=(); for ((i = o; i < n; i += f)); do R+=(${C[i]}); done; }
( timeout $(rest) ./$W/loeser$X "$D" datei "${C[@]:0:NL}" > $W/loeser.txt 2>&1 ) &
( half 2 0 $NS; timeout $(rest) ./$W/loeser$X "$D" siegel "${R[@]}" > $W/siegel1.txt 2>&1; half 3 0 $NP; LAEUFE=3 timeout $(rest) ./$W/durchspielen$X "$D" "${R[@]}" > $W/spiel1.txt 2>&1 ) &
( half 2 1 $NS; [ ${#R[@]} -gt 0 ] && timeout $(rest) ./$W/loeser$X "$D" siegel "${R[@]}" > $W/siegel2.txt 2>&1; half 3 1 $NP; [ ${#R[@]} -gt 0 ] && LAEUFE=3 timeout $(rest) ./$W/durchspielen$X "$D" "${R[@]}" > $W/spiel2.txt 2>&1 ) &
( half 3 2 $NP; [ ${#R[@]} -gt 0 ] && LAEUFE=3 timeout $(rest) ./$W/durchspielen$X "$D" "${R[@]}" > $W/spiel3.txt 2>&1 ) &
wait
# ---- the solver
cat $W/loeser.txt | tr -d '\r' > $W/l.txt; SOLVED=$(grep -c ": geloest" $W/l.txt); GONE=$(grep -c "bis zum Ausgang" $W/l.txt); WET=$(grep -c "NUR SCHWIMMEND" $W/l.txt); DONE=$(( SOLVED + $(grep -cE "KEINE LOESUNG|Grenze|abgebrochen|nicht gebaut" $W/l.txt) ))
v=ok; { [ $DONE -lt $NL ] || [ $SOLVED -lt $NL ] || [ $GONE -lt $NL ] || [ $WET -gt 0 ]; } && v=FEHLER
AVG=$(sed -n 's/.*bis zum Ausgang, \([0-9]*\):\([0-9]*\) Min.*/\1 \2/p' $W/l.txt | awk '{ s += $1 * 60 + $2; if ($1 * 60 + $2 < k || !k) k = $1 * 60 + $2 } END { if (NR) printf "reiner Weg ohne Kampf im Mittel %d:%02d, kuerzester %d:%02d", s / NR / 60, int(s / NR) % 60, k / 60, k % 60 }')
printf "LOESER   %-7s %d von %d Karten geloest, %d nachgelaufen, %d nur schwimmend; %s\n" $v $SOLVED $NL $GONE $WET "$AVG"
[ $DONE -lt $NL ] && v=FEHLER && echo "         NICHT FERTIG in der Zeit: $((NL - DONE)) Karten fehlen, die naechste waere ${C[DONE]}"
grep -E "KEINE LOESUNG|Grenze|abgebrochen|NUR SCHWIMMEND|NICHT bis|nicht gebaut" $W/l.txt | cut -c1-200 | sed 's/^ */         /' | head -8
# ---- the locks
cat $W/siegel1.txt $W/siegel2.txt | tr -d '\r' > $W/s.txt
awk -v n=$NS '/^Siegel:/ { } / Schloesser, / { m++; s += $2; k += $4; t += $6; a += $8; u += $10; o += $12; if (/FEHLER/) bad++ } /geloest|Grenze|KEINE LOESUNG/ { } /Grenze erreicht$/ { } END { printf "SIEGEL   %-7s %d von %d Karten, je Karte %.1f Schloesser: %d noetig, %d Schatz, %d Abkuerzung, %d umgangen, %d unklar\n", (bad || u || m < n) ? "FEHLER" : o ? "UNKLAR" : "ok", m, n, m ? s / m : 0, k, t, a, u, o }' $W/s.txt | tee $W/u.txt
grep -E "^  .*(UMGANGEN|UNNUETZ|UNKLAR|KEIN|WIDERSPRUCH|NUR SCHWIMMEND)" $W/s.txt | cut -c1-200 | sed 's/^ */         /' | head -8
# ---- played by four people
cat $W/spiel1.txt $W/spiel2.txt $W/spiel3.txt | tr -d '\r' > $W/p.txt
awk -v n=$NP '/^Karte / { m++; c = $2; sub(":", "", c); o += $4; O += $6; e += $8; E += $10; h += $12; if ($8 == 0) { nie = nie " " c; b++ } if ($12 * 2 > $6 + $10) { hang = hang " " c } }
  /GESCHAFFT|nicht  / { r++; split($0, q, "Tote "); d += q[2]; if (/noch 0 Schuss/) dry++; if ($2 == "leicht") { for (i = 1; i <= NF; i++) if ($i ~ /^[0-9]+:[0-9][0-9],$/) { split($i, z, ":"); t += z[1] * 60 + z[2]; tn++; break } } }
  END { p = E ? int(100 * e / E) : 0; po = O ? int(100 * o / O) : 0; v = (m < n || hang != "") ? "FEHLER" : (p < 60 || b * 3 > m) ? "ZUSCHWER" : (po > 95 && p > 99 && d / (r ? r : 1) < .3) ? "ZULEICHT" : "ok";
    printf "SPIELEN  %-7s %d von %d Karten: Monster wie im Original %d %% geschafft, leicht %d %% (Originalkarten: 33 %% und 80 %%), Tote je Lauf %.1f, leicht %d:%02d Minuten, ohne Munition stecken geblieben %d, haengt %d\n", v, m, n, po, p, r ? d / r : 0, tn ? t / tn / 60 : 0, tn ? int(t / tn) % 60 : 0, dry, h;
    if (nie != "") print "         auch leicht nie geschafft:" nie; if (hang != "") print "         HAENGT, ohne dass ein Monster im Weg steht:" hang }' $W/p.txt | tee -a $W/u.txt
grep -h "HAENGT$" $W/p.txt | cut -c1-230 | sed 's/^ */         /; s/ von 4 draussen.*geheilt//' | head -3
echo "== $((SECONDS - T0)) s; alles ausfuehrlich in port/$W/"; [ -f "$GAME" ] && echo "   Bogen mit Plan und Bildern: py -3 tools/kartenbogen.py bogen.png ${C[0]}   (nimmt port/$GAME)"
grep -qE "FEHLER" $W/m.txt $W/s.txt $W/u.txt && exit 1; [ $v = ok ]
