#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
# scripts/build_web.sh creates the bootstrap from the LFS game data first.
emcmake cmake -S . -B build/wasm-check -DCMAKE_BUILD_TYPE=Release -DREDLINE_BUILD_WASM_TESTS=ON
cmake --build build/wasm-check --parallel --target opponent_colors_node background_runtime_node gameplay_runtime_node grid_runtime_node driver_runtime_node input_runtime_node replay_runtime_node modes_runtime_node weather_runtime_node content_runtime_node redplug_runtime_node texture_decode_node runtime_assets_node road_runtime_node vehicle_runtime_node scene_session_node ai_runtime_node track_effects_node ui_runtime_node menu_runtime_node
node build/wasm-tests/redplug_runtime.cjs
node build/wasm-tests/texture_decode.cjs
for TEST in opponent_colors background_runtime gameplay_runtime grid_runtime driver_runtime input_runtime replay_runtime modes_runtime weather_runtime content_runtime runtime_assets road_runtime vehicle_runtime scene_session ai_runtime track_effects ui_runtime menu_runtime; do
  node "build/wasm-tests/${TEST}.cjs" /runtime.rlbin
done
python3 tests/compare_road_traces.py
python3 tests/compare_vehicle_traces.py
python3 tests/compare_scene_traces.py
python3 tests/compare_ai_traces.py
