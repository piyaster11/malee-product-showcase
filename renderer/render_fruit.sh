#!/usr/bin/env bash
# Render Malee Fruit Juice splash layers: 5 flavour families x 2 pack variants (L = 1000 ml carton, S = 200/180 ml) x 3 layers
# usage: renderer/render_fruit.sh [W] [families...]
set -e
cd "$(dirname "$0")/.."
W=$1; [ -z "$W" ] && W=1200; shift || true; FAMS="$*"; [ -z "$FAMS" ] && FAMS="1 2 3 4 5"
g++ -O3 -march=native -std=c++17 -pthread renderer/renderer.cpp -o renderer/renderer
mkdir -p work/raw assets/render
for f in $FAMS; do
 for v in L S; do
  if [ $v = L ]; then VAR=0; ASP=0.38; HW=3.4; else VAR=1; ASP=0.45; HW=2.9; fi
  for m in shadow back front; do
   ./renderer/renderer $VAR $m work/raw/fj$f$v-$m.rgba $W $ASP $HW -0.1 $f
   python3 renderer/rgba2webp.py $W work/raw/fj$f$v-$m.rgba assets/render/fj$f$v-$m.webp
  done
 done
done
ls -la assets/render/fj*
