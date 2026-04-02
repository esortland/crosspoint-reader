#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build/txt_wrap_benchmark"
BINARY="$BUILD_DIR/TxtWrapBenchmark"

mkdir -p "$BUILD_DIR"

c++ -std=c++20 -O2 -Wall -Wextra -pedantic -I"$ROOT_DIR" \
  "$ROOT_DIR/test/txt_wrap_benchmark/TxtWrapBenchmark.cpp" \
  -o "$BINARY"

"$BINARY"
