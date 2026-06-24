#!/usr/bin/env bash
# Build the WASM solver module (balatro.js + balatro.wasm) from balatro_wasm.cpp.
# Requires the Emscripten SDK (emcc/em++) on PATH.
#
# Single-threaded build: no SharedArrayBuffer, so no COOP/COEP headers are
# needed and the result works on plain GitHub Pages.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p public

em++ balatro_wasm.cpp -O3 -std=c++17 -lembind \
  -fwasm-exceptions \
  -s MODULARIZE=1 \
  -s EXPORT_NAME=createBalatroModule \
  -s ENVIRONMENT=web,worker \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s MAXIMUM_MEMORY=1073741824 \
  -s INITIAL_MEMORY=33554432 \
  -o public/balatro.js

echo "Built balatro.js + balatro.wasm"
