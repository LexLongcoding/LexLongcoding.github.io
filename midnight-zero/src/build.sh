#!/bin/sh
# Rebuilds ../index.html. Needs a checkout of the MidnightZero repo, a C++17 compiler, Python 3 and:
#   pip install ziglang fonttools brotli
# Usage: ./build.sh /path/to/MidnightZero
set -e
cd "$(dirname "$0")"
REPO=$(cd "${1:-../../../MidnightZero}" && pwd)
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
${CXX:-c++} -std=c++17 -O1 -I"$REPO/Source" meta.cpp -o "$OUT/meta"
"$OUT/meta" > "$OUT/meta.json"
python3 -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -mcpu=generic+simd128 -std=c++17 -O3 -ffast-math -fno-finite-math-only \
    -I"$REPO/Source" -s engine.cpp -o "$OUT/engine.wasm"
python3 build.py "$REPO" "$OUT"
