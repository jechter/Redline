# Port status — asset/rendering bootstrap

## Working now

- Root CMake build with explicit native-tool and wasm-preview targets; no proprietary headers or libraries in either target.
- Original `vectors.cpp` compiled for both native and wasm, with a small `REDLINE_PORTABLE` allocation/block-copy seam. Historical Mac behavior remains under the other branch. `vectors.h` now includes the math declarations it used to inherit from the prefix header.
- All **350 `.mdl`**, **1,002 `.txr`**, and **7 `.road`** assets pass checked structural parsing after package decompression.
- Static dependency audit starting at `500gt.car`, `city2.mapinfo`, `sunset.env` and `test.font`: **212 resolved assets, no missing explicit references**. Audit keys come from `TestForFile` declarations in the original parser. This does not cover every dynamically synthesized name or optional texture variant.
- Deterministic generated preview bundle with **66 model/texture-variant meshes** and **86 textures**, original source hashes, three stock cars (Mustang/Mini/Diablo), their interiors/wheels, and the City Short Circuit's model/entity instances.
- Original file resolution priority (`.txr`, `.ima`, original name), indexed texture variants, original 1-based model indexes, high-bit force-opaque face flags, map object transforms and multitexture UVs are handled explicitly.
- Texture caches use their existing <=512px mip levels. Offline Pillow DDS decoding handles DXT1/3/5; runtime receives RGBA and needs no texture-compression extension.
- C++ WebGL 2 renderer with buffered meshes, base textures/lightmaps, directional shading, alpha test/blending, per-material culling/wrap, fog, resize, orbit/zoom/pan and scene/car selection. Uses a browser-owned nonblocking frame loop.
- URL advertisement assets select their offline images; no retired network endpoints are contacted. A legacy `banner.pct` without a cached texture is currently an explicit placeholder (recorded in bundle warnings).

## Important findings

Road files deliberately store **positive infinity in the racing-line field** as an interpolation sentinel (`track > 1` in the old compiler). Other nonfinite geometry is rejected; this sentinel is allowed. Historical models may also have trailing bytes, which are left uninterpreted rather than mistaken for more array data.

Preview geometry is converted from the original disk layouts, not reconstructed from screenshots. The original runtime asset parser and renderer have **not** been fully ported. Visible road surfaces in the city scene are original scene models; the procedural collision/road compiler is not yet executing in the browser.

## Tests performed

- CTest: **4/4 passed** (original vector/portable-memory core, bounded decoder, package tables, binary formats/definition records).
- Original vector/portable-memory tests and bounded-decoder tests compiled to wasm and executed successfully under Node.
- Decoder's 50,000 deterministic malformed-input cases passed under **Clang 19 AddressSanitizer + UndefinedBehaviorSanitizer**. This supersedes the earlier missing-runtime limitation in the initial decoder report; it is not exhaustive fuzz coverage.
- Full package compatibility: all 1,623 nonempty entries matched the original decoder byte-for-byte (previous milestone).
- Browser smoke test passed under headless Chromium/SwiftShader: three cars, city scene, drag/reset/auto-orbit, advancing WASM frames, zero GL errors, 390px mobile layout, and clear missing-manifest error handling. No measured performance/parity claim for physical GPUs or other browsers yet.

Reproduce the browser test with Playwright available on `NODE_PATH`, while serving `build/web`:

```sh
npm install --prefix /tmp/redline-test-deps playwright
/tmp/redline-test-deps/node_modules/.bin/playwright install chromium
NODE_PATH=/tmp/redline-test-deps/node_modules node tests/browser_smoke.cjs
```

For sanitizer testing on a compiler installation with its runtimes:

```sh
clang++-19 -std=c++17 -O1 -g -fsanitize=address,undefined \
  -fno-omit-frame-pointer tools/asset/lzrw3a.cpp tests/asset_decoder_test.cpp \
  -o /tmp/redline-decoder-test
/tmp/redline-decoder-test
```

## Not done / next slice

This completes a useful M0/M1/M2 vertical slice, **not all acceptance gates of those milestones**. Missing: legacy `MemoryChecksum` compatibility, full payload-semantic tests, portable runtime file/config/parser layer, audio and network offline interfaces, original GL material/effect parity and context restoration. The current context-loss handler asks for a reload.

Next implementation slice:

1. Port the original parser and runtime asset-reference API behind portable memory/types/files, feeding it the already-verified decoded stock assets. Keep disk data immutable and cache parsed state separately to avoid repeated endian swapping.
2. Port road/contact compilation and validate sample ground heights/racing-line interpolation against the original routines. Add deterministic simulation seed/reset and numeric trace tests before browser driving.
3. Separate `GameFrame()` tick operations from wall-time/render waits, preserving order and **75 Hz**. Wire a direct solo-race bootstrap before tackling nested menus.
4. Restore the original car/tire/collision/controls logic with explicit disabled sound/network/FFB hooks. Do not substitute arcade movement for the original physics merely to make the preview drivable.
5. Then restore UI/replays/audio/effects and pursue the remaining milestones in `WASM_PORT_PLAN.md`.

Current rendering is intentionally approximate: no reflection pass, per-triangle transparency sort, original environment lighting, shadow/stencil passes, procedural road generation, animated textures or full material parity. Cars are static assets, not simulated vehicles. No SDK code was copied into the new platform or browser implementations.
