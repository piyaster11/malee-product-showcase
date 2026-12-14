#!/usr/bin/env bash
# Render Malee Canned Fruit splash layers: 7 syrup families x can variants x 3 layers (shadow/back/front)
#  families: 1 longan, 2 lychee, 3 rambutan, 4 fruit cocktail, 5 toddy palm, 6 water chestnut, 7 rambutan + pineapple
#  variants: T = tall round can (20 oz / 8.25 oz), Q = squat 6 oz can (families 1-3 only)
# usage: renderer/render_canned.sh [W] [families...]
set -e
cd "$(dirname "$0")/.."
W=$1; [ -z "$W" ] && W=1200; shift || true; FAMS="$*"; [ -z "$FAMS" ] && FAMS="1 2 3 4 5 6 7"
g++ -O3 -march=native -std=c++17 -pthread renderer/renderer.cpp -o renderer/renderer
mkdir -p work/raw assets/render
for f in $FAMS; do
 VARS="T"; [ $f -le 3 ] && VARS="T Q"
 for v in $VARS; do
  if [ $v = T ]; then VAR=0; ASP=0.69; HW=3.3; else VAR=1; ASP=1.16; HW=2.3; fi
  for m in shadow back front; do
   ./renderer/renderer $VAR $m work/raw/cf$f$v-$m.rgba $W $ASP $HW -0.1 $((f+10))
   python3 renderer/rgba2webp.py $W work/raw/cf$f$v-$m.rgba assets/render/cf$f$v-$m.webp
  done
 done
done
ls -la assets/render/cf*
