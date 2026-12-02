#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/wasm-tests
# scripts/build_web.sh creates this bootstrap from the LFS game data first.
for TEST in runtime_assets road_runtime; do
  em++ -std=c++17 -O2 -DREDLINE_PORTABLE=1 -Isource -Iplatform \
    -Wno-writable-strings -fno-strict-aliasing -fexceptions \
    "tests/${TEST}_test.cpp" source/fileio.cpp source/parser.cpp \
    source/vectors.cpp source/roads.cpp platform/runtime_assets.cpp \
    platform/road_runtime.cpp platform/road_world.cpp \
    -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sDISABLE_EXCEPTION_CATCHING=0 \
    --embed-file build/web/assets/runtime.rlbin@/runtime.rlbin \
    -o "build/wasm-tests/${TEST}.cjs"
  node "build/wasm-tests/${TEST}.cjs" /runtime.rlbin
done
python3 tests/compare_road_traces.py
