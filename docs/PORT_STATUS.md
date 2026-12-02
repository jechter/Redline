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

## Milestone 02 — original runtime definitions

The preview now compiles **the original `fileio.cpp` and `parser.cpp`** into WebAssembly alongside `vectors.cpp`. Vehicle mass/power shown in the sidebar are obtained from the original C++ parser's typed structs, not the offline scene JSON. This advances the first item of the next-slice list above; road/contact compilation and physics are still next.

### Runtime bootstrap and ownership

`tools/asset/build_runtime.py` generates `assets/runtime.rlbin` (710,365 bytes): all **1,623** original canonical filenames plus **115** resident original payloads (108 text definitions and 7 binary roads). Absent model/texture/audio payloads remain explicitly nonresident in this runtime name index; the visual preview still loads its separately converted GPU assets. Requesting a nonresident payload throws a descriptive error, not an empty or fabricated asset. This is the initial dependency-bundle seam, not a fully general streaming/plugin loader.

The runtime backend implements lazy reads, partial reads, case-insensitive lookup, cached typed parsing and safe release/remount. Each definition's nested allocations belong to an allocation group with a 64 MiB per-definition budget, released as a unit on parse failure or unmount. Raw loaded bytes have a separate lifetime and are unchanged by successful stock parsing. Parsed cache type/struct-size mismatches are rejected. Stock writes, rescans and legacy `MemoryChecksum` calls explicitly fail; writable config/IDBFS overlays and legacy checksum compatibility are **not implemented**. Portable `FileInitIO()` initializes the runtime index only; it does not claim the old checksum gate has passed.

The original parser's field handlers remain in use. Portable guards check counts/indexes, numeric values and string destination sizes before evaluating legacy array-pointer expressions. Bounded line reading fixes an EOF overread, handles CR/LF/CRLF and final lines without a newline, and rejects oversized lines. The parser now returns an explicit success value. The original signed checksum constant array was made unsigned to compile cleanly without narrowing; no checksum values were altered.

A full stock sweep reports **67 malformed quoted-string fields** ignored for compatibility (several original roadtypes omit the closing quote). This matches the old helper's ignore behavior; the new path counts those diagnostics rather than repairing the data or treating the files as valid strict syntax. This is not a claim that arbitrary untrusted plugins have been exhaustively fuzzed.

### Verification

- CTest **5/5 passed**, including fixture-based runtime API/parse-error/cache/ownership tests.
- Native integration sweep: all **108** resident stock text definitions parsed twice across remounts; exact raw bytes preserved; known Mustang mass/power/wheel count checked.
- The same fixture and full-stock tests passed as wasm under Node, including exception/failure paths and repeated remounts.
- Full native runtime tests passed under Clang 19 ASan/UBSan, with leak checking, including all stock definitions and release-without-reload cleanup.
- Browser smoke test checks 108 parsed definitions, 1,623 indexed names, Mustang mass 1,528 kg, power 264,723 W and 4 wheels, plus the previous visual/interaction/error checks.

### Deferred tire/transparency issue (author feedback)

Tire sidewalls can appear with inside surfaces ahead of outside surfaces. No wheel rotation/transform change has been made: this may be the preview's coarse transparent-group ordering/depth-write behavior, not an orientation error. Address it for the whole-game renderer later. Prefer alpha-tested/cutout rendering with solid visible pixels writing depth, rather than porting the old manual sort of every transparent polygon. Genuine translucent glass/particles still need an appropriate blended/depth-managed pass. Acceptance scenes must include both sides of the wheels, overlapping vehicles, glass, fences and foliage. See the rendering migration section of `WASM_PORT_PLAN.md`.
