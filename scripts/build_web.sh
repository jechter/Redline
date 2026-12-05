#!/bin/sh
# Run from any directory. Requires CMake, a C++ compiler, Emscripten, Node.js and Pillow.
set -eu
cd "$(dirname "$0")/.."
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --parallel
ctest --test-dir build/native --output-on-failure
node tests/profile_test.cjs
# Library suffix differs on macOS.
LIB=build/native/tools/asset/libredline_lzrw3a.so
if [ "$(uname -s)" = Darwin ]; then LIB=build/native/tools/asset/libredline_lzrw3a.dylib; fi
python3 tools/asset/audit_dependencies.py data.redplug --decoder "$LIB" --output build/dependency-audit.json
python3 tools/asset/build_preview.py data.redplug --decoder "$LIB" --output build/web/assets
python3 tools/asset/build_runtime.py data.redplug --decoder "$LIB" --output build/web/assets/runtime.rlbin
build/native/opponent_colors_test data.redplug
build/native/background_runtime_test data.redplug
build/native/gameplay_runtime_test data.redplug
build/native/grid_runtime_test data.redplug
build/native/driver_runtime_test
build/native/input_runtime_test data.redplug
build/native/replay_runtime_test data.redplug
build/native/modes_runtime_test data.redplug
build/native/weather_runtime_test data.redplug
build/native/content_runtime_test data.redplug
build/native/redplug_runtime_test data.redplug
build/native/runtime_assets_test build/web/assets/runtime.rlbin
build/native/road_runtime_test build/web/assets/runtime.rlbin
build/native/vehicle_runtime_test build/web/assets/runtime.rlbin
build/native/ui_runtime_test build/web/assets/runtime.rlbin
build/native/menu_runtime_test build/web/assets/runtime.rlbin
build/native/scene_session_test build/web/assets/runtime.rlbin
build/native/ai_runtime_test build/web/assets/runtime.rlbin
cp data.redplug build/web/assets/data.redplug
emcmake cmake -S . -B build/web -DCMAKE_BUILD_TYPE=Release
cmake --build build/web --parallel
printf '\nBuilt preview. Serve build/web over HTTP (not file://).\n'
