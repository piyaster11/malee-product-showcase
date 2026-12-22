#!/usr/bin/env bash
# Render Vegetable Juice / Dairy / Plant-Based splash layers.
# families: 21 green veg, 22 red veg, 23 pasteurized dairy, 24 UHT dairy, 25 plant-based corn
# usage: renderer/render_extra.sh [W]
set -e
cd "$(dirname "$0")/.."
W=$1; [ -z "$W" ] && W=900
g++ -O3 -march=native -std=c++17 -pthread renderer/renderer.cpp -o renderer/renderer
mkdir -p work/raw assets/render
render(){ # fam var prefix aspect height
  local f=$1 v=$2 p=$3 asp=$4 hw=$5
  for m in shadow back front; do
    ./renderer/renderer $v $m work/raw/${p}-$m.rgba $W $asp $hw -0.1 $f
    python3 renderer/rgba2webp.py $W work/raw/${p}-$m.rgba assets/render/${p}-$m.webp
  done
}
render 21 0 vj1L 0.38 3.4
render 21 1 vj1S 0.42 2.9
render 22 0 vj2L 0.38 3.4
render 22 1 vj2S 0.42 2.9
render 23 0 dyB  0.42 3.3
render 23 1 dyS  0.46 2.7
render 24 0 dyU  0.48 3.1
render 24 1 dyu  0.50 2.6
render 25 0 pbC  0.46 3.2
ls -la assets/render/vj* assets/render/dy* assets/render/pb*
