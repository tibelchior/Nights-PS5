#!/bin/sh
# Build and run the recompiled game on the Mac. usage: tools/run-host.sh "<Steam game folder>"
# NIGHTS_RUN_SECONDS=<n> quits by itself; DIRT3_SCREENSHOT_DIR=<dir> saves frames (bridge option).
set -e
G=${1:?Steam game folder}
cd "$(dirname "$0")/.."
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/host --target nights
NIGHTS_DATA_DIR=${NIGHTS_DATA_DIR:-$PWD/build/data} exec build/host/nights "$G"
