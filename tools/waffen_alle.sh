#!/usr/bin/env bash
# builds waffen/waffen_rechts.dat from the chosen pictures and copies it next to the program
cd "$(dirname "$0")/.."
py -3 -I tools/waffen_bau.py waffen/waffen_rechts.dat 1:c 2:c 3:a 4:c 5:a 6:a 7:a 8:a 9:a 10:a 11:a 12:c 13:a 14:a 15:a 16:a 17:a 18:a 19:a 20:a 21:a 23:e 24:d 25:f4:grau=1,mx=424,my=412 26:a
py -3 -I tools/waffen_loecher.py waffen/waffen_rechts.dat          # holes where green of a gun went with the backdrop
cp waffen/waffen_rechts.dat SuperHiredGuns/
