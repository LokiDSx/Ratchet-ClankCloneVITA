#!/usr/bin/env bash
# Builds ratchet_clone_vita.vpk. Requires VitaSDK (with vita2d, SDL2 and
# SDL2_mixer), CMake and Ninja.
#
#   ./build_vita.sh                 # build_vita/ratchet_clone_vita.vpk
#   VITASDK=/opt/vitasdk ./build_vita.sh
#
# The game data is not part of the package: RP1, RP2 and RP3 from the original
# jar go into ux0:data/CloneHome/data/ on the console.
set -euo pipefail
cd "$(dirname "$0")"

: "${VITASDK:=/c/vitasdk}"
export VITASDK
export PATH="$VITASDK/bin:$PATH"

cmake -G Ninja -S . -B build_vita \
  -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build_vita

ls -l build_vita/ratchet_clone_vita.vpk
