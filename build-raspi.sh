#!/bin/bash
# Cross-compile spot-clock-lvgl for the Raspberry Pi (armv7, Raspbian 13).
#
# Uses the existing rpi2 sysroot + Arm GNU toolchain via cmake/raspi-toolchain.cmake.
# The display/input path is fbdev (/dev/fb0) + evdev, selected by SPOT_CLOCK_PI,
# so no Wayland compositor (cage) is required.
#
#   ./build-raspi.sh            build only
#   ./build-raspi.sh --deploy   build, then copy to the Pi as ~/spot-clock
set -euo pipefail
cd "$(dirname "$0")"

BUILD_DIR=build-raspi
TOOLCHAIN_FILE=cmake/raspi-toolchain.cmake

cmake -S . -B "$BUILD_DIR" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo
echo "Built: $BUILD_DIR/spot-clock (ARM)"

if [[ "${1:-}" == "--deploy" ]]; then
    scp "$BUILD_DIR/spot-clock" raspi:spot-clock
    echo "Deployed to raspi:~/spot-clock"
    echo "Run on the Pi:  ./spot-clock"
fi