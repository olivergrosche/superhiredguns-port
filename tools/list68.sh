#!/usr/bin/env bash
# shows a part of the disassembled game program: list68.sh <from> <to>   (addresses with five hex digits; bin/hg_all.txt comes from tools/all68.py)
awk -v a="x$1" -v b="x$2" '{ k="x" $1; if (k>=a && k<=b) print }' "$(dirname "$0")/../bin/hg_all.txt" | cut -c1-58 | paste - - - - | sed 's/\t/  /g;s/   */  /g'
