#!/bin/sh
# Differential test of the SSE/MMX translations against the CPU (Rosetta on Apple silicon).
set -e
cd "$(dirname "$0")/.."
T=build/lifter-test
mkdir -p $T
python3 tests/lifter/gen_cases.py
python3 tests/lifter/assemble.py
R=tools/recomp
Z=build/tools
[ -f $Z/build.ninja ] || [ -f $Z/Makefile ] || { echo "build the tools first"; exit 1; }
LIBS=$(find $Z -name '*.a' | grep -v lifter_test | tr '\n' ' ')
INC=$(find $Z/_deps ../I76-PS5/build/host/_deps -type d \( -name include -o -name zydis-build -o -name zycore-build \) 2>/dev/null | sed 's/^/-I/' | tr '\n' ' ')
clang++ -std=c++20 -O1 -I$R -Iruntime/include -Itests/lifter $INC tests/lifter/testgen.cpp \
  $R/codegen/fn_lifter.cpp $R/codegen/lift_base.cpp $R/codegen/lift_sse.cpp $R/codegen/lift_x87.cpp $R/codegen/lifter.cpp \
  $R/analysis/*.cpp $R/pe/*.cpp $(find $Z -name 'libZy*.a') -o $T/testgen
$T/testgen tests/lifter/cases.txt tests/lifter/cases.bin.txt $T/cases.c
clang -arch x86_64 -O1 -w -frounding-math -ffp-contract=off -Iruntime/include -Itests/lifter -c $T/cases.c -o $T/cases.o
clang++ -arch x86_64 -std=c++20 -O1 -Iruntime/include -Itests/lifter tests/lifter/runner_native.cpp $T/cases.o -o $T/runner
$T/runner
