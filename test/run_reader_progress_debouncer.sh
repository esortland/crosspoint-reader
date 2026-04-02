#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build/reader_progress_debouncer"
BINARY="$BUILD_DIR/ReaderProgressDebouncerTest"

mkdir -p "$BUILD_DIR"

c++ -std=c++20 -O2 -Wall -Wextra -pedantic -I"$ROOT_DIR" \
  "$ROOT_DIR/test/reader_progress/ReaderProgressDebouncerTest.cpp" \
  -o "$BINARY"

"$BINARY"
