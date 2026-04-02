#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build/xtc_render_benchmark"
BINARY="$BUILD_DIR/Xtc2BitRenderBenchmark"

mkdir -p "$BUILD_DIR"

c++ -std=c++20 -O2 -Wall -Wextra -pedantic -I"$ROOT_DIR" \
  "$ROOT_DIR/test/xtc_render_benchmark/Xtc2BitRenderBenchmark.cpp" \
  -o "$BINARY"

"$BINARY"
