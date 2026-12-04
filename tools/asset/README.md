# Portable package validation (M0)

These tools do not require Carbon, Ambrosia SDKs, or a running game. Original packer sources remain unchanged under `packer/`.

## Build and test

```sh
cmake -S tools/asset -B /tmp/redline-assets-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/redline-assets-build
ctest --test-dir /tmp/redline-assets-build --output-on-failure
python3 tools/asset/inspect_package.py data.redplug \
  --decoder /tmp/redline-assets-build/libredline_lzrw3a.so \
  --manifest /tmp/redline-data-manifest.json
```

On macOS use the built `.dylib` library instead of `.so`. The inspector itself uses only Python's standard library. Omit `--decoder` for table-only validation. The default decoded-entry allocation cap is 128 MiB; change it explicitly with `--max-entry-mib` for larger trusted inputs. Keep generated manifests outside Git for now.

`lzrw3a.cpp` is a new bounded decoder based on the algorithm in Ross Williams' public-domain implementation. It uses offsets instead of pointer-width-dependent hash entries. It supports initial dictionary matches, overlapping copies and literal/copy blocks, checks input/output bounds, and requires the exact declared decoded size. This is a decoder only, not a compressor or general-purpose sandbox. The C ABI expects separate, valid caller-provided buffers; partial output on error must be discarded.

The inspector validates the magic, table size, names, duplicates and payload ranges/overlap. It skips all-zero table slots and hashes each decoded asset into a deterministic JSON manifest without extracting asset files. It reads the whole original package into host memory; this is an offline diagnostic tool, not the eventual browser streaming loader.

## Results on the supplied data

- All **1,623 nonempty entries** decoded successfully, with exact declared output sizes: **617,921,798 bytes** in total.
- Compared every decoded entry byte-for-byte against the supplied original `compress_decompress` implementation using a temporary native wrapper: **all matched**. The wrapper was built as C++14 on this LP64 Linux host with work memory sized for 4,096 native pointers plus alignment padding. This checks compatibility, not the memory safety of the historical implementation; only trusted package data was passed to it.
- Package SHA-256: `ecd95f91ec9ecdee45de2af44a5f79650c1d32e35f9260effc41ed8d282a5379`.
- Unit tests cover copy mode, literal mode, initial dictionary references, overlapping matches, truncation and output-length failures, plus 50,000 deterministic random malformed decoder inputs and malformed package tables.
- CTest: **2/2 passed**. An AddressSanitizer/UndefinedBehaviorSanitizer build was attempted, but the installed Clang lacks its sanitizer runtime libraries; that limitation was subsequently resolved by installing Clang 19 with its runtimes. The same test now passes under AddressSanitizer and UndefinedBehaviorSanitizer (see `docs/PORT_STATUS.md`). This remains bounded deterministic testing, not exhaustive fuzz coverage.
- Representative car/map/font/environment definitions decoded to plausible original text. A sound sample (`barricade.wav.ima`) starts with `asnd` and contains `mIMA`: it is not simply a standard WAV renamed `.ima`. Its container and codec still need a separate decoder/conversion test.

The full manifest from this workspace is at `/persistent/redline-reference/data-manifest.json`. Decoded hashes establish a repeatable baseline; they do not prove that the assets match the game's legacy `MemoryChecksum` values or that every binary asset parses/render correctly. Next: validate model/road/texture headers and stock-car/track dependency closure, then implement the portable runtime.


### Original UI images

Preview manifest v6 retains original full-resolution font, gauges, UI sprites and map overviews, and adds original menu/map sprites and demand-loaded car paint variants. Rebuild frontend and assets together: 123 meshes, 190 textures, approximately 112.9 MiB including audio/runtime. Paint variants are indexed by `scene.cars[].variants` and cached after first upload. Building these requires ImageMagick (`magick` or `convert`) for uncached PICT images, in addition to Pillow. The bounded/timed offline converter in `images.py` preserves decoded channels and fails required UI image conversion rather than substituting placeholders. No QuickTime/Mac SDK is needed or redistributed. ImageMagick output has not been compared against an executing QuickTime importer; keep that reference-validation distinction explicit. World-preview mip selection remains separate from full-resolution UI loading.


### Runtime package loading (milestone 15)

The generated v6 bundle remains an explicit diagnostic control and supplies a few uncached base-image fallbacks. The default browser now mounts the original `data.redplug` through `platform/redplug.*`, using this same independent bounded decoder compiled into wasm, and accepts additional browser-selected redplug files. Cached DXT/RGB/RGBA/luminance texture mip chains are loaded directly, without the generated-world 512px cap or GPU mip regeneration. Original model records and audio are decoded at runtime. Unsupported plug-in images fail rather than use stock fallbacks. Build/deploy must now include `assets/data.redplug` as well as frontend/fallback data. See [package support and loading profiles](../../docs/REDPLUG.md); this is not universal plug-in or renderer/reference parity.


### Expanded base-image fallbacks (milestone 16)

Manifest v7 retains the diagnostic generated meshes but adds full-resolution decoded pixels for uncached base PICT/TIFF images needed by the full stock catalog. The current manifest has 123 generated meshes / 249 textures; output including the original archive is ~365.5 MiB. This is deployment size, not initial demand-loaded graphics size. Rebuild frontend and data together. Runtime supports all stock cars/maps via original definitions/models/cached mips, with deferred graphics preparation; only unchanged base images can use these fallbacks. The legacy banner conversion/placeholder limitation remains. See [the full catalog status](../../docs/CONTENT_CATALOG.md).


Milestone 17 adds a checked single-image four-plane PICT DirectBitsRect/PackBits alpha path (`images.py`): stock snowflakes have white RGB and a real alpha mask, which ImageMagick discards. No synthesized mask/color key is used. Other PICT compositing/importer parity remains unverified. Run `python3 tests/test_images.py`; rebuild static assets to pick up corrected pixels (schema v7 unchanged).
