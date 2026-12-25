#!/bin/bash
# Build spot-clock-lvgl for the host Linux (SDL2 window).
set -euo pipefail
cd "$(dirname "$0")"

BUILD_DIR=build-host
cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo
echo "Built: $BUILD_DIR/spot-clock"
echo "Run:   $BUILD_DIR/spot-clock"