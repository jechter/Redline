#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/wasm-tests
# scripts/build_web.sh creates this bootstrap from the LFS game data first.
em++ -std=c++17 -O2 -DREDLINE_PORTABLE=1 -Isource -Iplatform \
  -Wno-writable-strings -fno-strict-aliasing -fexceptions \
  tests/runtime_assets_test.cpp source/fileio.cpp source/parser.cpp \
  source/vectors.cpp platform/runtime_assets.cpp \
  -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sDISABLE_EXCEPTION_CATCHING=0 \
  --embed-file build/web/assets/runtime.rlbin@/runtime.rlbin \
  -o build/wasm-tests/runtime.cjs
node build/wasm-tests/runtime.cjs /runtime.rlbin
