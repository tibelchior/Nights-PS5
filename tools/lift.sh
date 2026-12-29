#!/bin/sh
# Recompile the unwrapped game exe to C (generated/ is private: never commit it).
# Build the recompiler first: cmake -S . -B build/tools -G Ninja && cmake --build build/tools
set -e
cd "$(dirname "$0")/.."
RECOMP=${RECOMP:-build/tools/tools/recomp/recomp}
rm -rf generated/lift
"$RECOMP" lift game/Nights.unpacked.exe --out generated/lift --tag nights --hooks tools/nights-hooks.txt
python3 tools/patch_lifted.py
