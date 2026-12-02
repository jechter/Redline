# Redline — WebAssembly port

Original Redline sources, with a work-in-progress browser port. **This is not yet a playable racing game.** The current build is an asset/rendering diagnostic: three stock cars and the City Short Circuit, rendered in C++/WebGL 2 with the original vector/matrix code. The original C++ file API/parser also runs in wasm and supplies the vehicle specifications shown in the sidebar.

## Build the browser preview

Requirements: Git LFS, CMake 3.16+, a C++17 compiler, Python 3.10+, Pillow, and Emscripten. Tested here with Emscripten **3.1.69**, Clang 19/21, CMake 4.2.3 and Pillow 12.1.1 on Linux ARM64. No Mac SDKs are needed. Emscripten must be on your PATH (`emcmake` and `em++`).

```sh
git lfs install
git lfs pull
# data.redplug must be the actual 214,022,786-byte file, not an LFS pointer.
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r tools/asset/requirements.txt
./scripts/build_web.sh
python3 -m http.server 8080 --directory build/web
```

Open <http://localhost:8080>. Select a car or the city scene. Drag to orbit, scroll/pinch to zoom, shift-drag to pan. In the city scene, use **Focus contact pin** and the slider to inspect the original road-contact routine. A recent browser supporting WebGL 2 is required. The preview loads ~42 MiB of generated scene data instead of the full 214 MB package. Asset generation is currently an offline build step; on-demand track bundles are still planned.

In AgentsInTheCloud, start the HTTP server in a tmux session and open port 8080 in a Browser view. Serve **only `build/web`**, not the repository or private SDK/reference directories.

Native tools/tests can be built independently:

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --parallel
ctest --test-dir build/native --output-on-failure
```

See [the porting plan](docs/WASM_PORT_PLAN.md) and [current milestone report](docs/PORT_STATUS.md).

## Layout

- `source/`: original game; only small explicit portability seams added so far.
- `packer/`: original packer/public-domain LZRW3-A sources, retained unchanged.
- `platform/`: independently written portable support.
- `browser/`: new diagnostic renderer and browser UI; not a replacement racing game.
- `tools/asset/`: bounded decompressor, checked disk readers, dependency audit and preview-bundle builder.
- `tests/`: native, wasm-compatible core/decoder tests and browser smoke test.
- `build/`: ignored generated output. Never commit generated textures/meshes alongside the source data.

`game.xcodeproj` still documents the historical build and sibling SDK/packer layout. The portable build does not use it. SDK reference files remain outside this repository. Original game/code/data rights are not changed by this port; see the original notices and `packer/README.md` for packer provenance. Review redistribution rights before publishing a hosted game.
