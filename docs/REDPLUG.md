# Original packages and loading profiles (milestones 15–16)

**Current expansion:** [milestone 16](CONTENT_CATALOG.md) expands the earlier three-car/two-track/four-wheel/Daylight slice. All 19 stock cars and maps are indexed, six-wheel/magic physics and environment choices are connected, and graphics are demand-loaded. Remaining renderer/weather/challenge limits still apply. Manifest v7 requires a rebuild.

## Loading third-party packages

The default browser path now mounts the **original `data.redplug`**, not just the generated `runtime.rlbin`. `platform/redplug.*` reads the original big-endian directory and uses the existing independently written, bounded LZRW3-A decoder. Entries are decoded lazily through the original file/parser API. No SDK code is used.

**Drag-and-drop:** Drop one or more `.redplug` plug-in files anywhere in the game window. They are added to the installed list and loaded **without reloading the page**. Redline returns to the original main menu. During a race, confirmation is required to end the race; cancelling leaves it paused. Files stay local to this browser/origin—nothing is uploaded.

Dropping a file with the same filename (case-insensitive) updates that installed slot without changing its precedence; other packages remain installed. Multiple files retain drop order. The entire batch is rejected on validation/storage failure, without partially changing the installed list or navigating away from the game. Header/directory/name/range validation happens before storage; native validation and existing codec/content support still determine playability during activation and later demand loads. Limits remain 16 plug-ins, 128 MiB each / 256 MiB combined. Folders and non-`.redplug` files are rejected. The original large `data.redplug` still uses **Browser tools → Base archive cache → Use local base file and reload**, not the plug-in drop path.

The existing file-picker flow is also available (it replaces the selected plug-in list rather than appending):

1. Open **Browser tools** (button or F2).
2. In **Redplug plug-ins**, choose one or more `.redplug` files.
3. Click **Apply selected plug-ins**.
4. Supported new cars/tracks/environments appear in the **original selection menus**. Original challenge locks still apply.

Files are stored as browser-local IndexedDB Blobs/Files. They are **not uploaded** to the HTTP server. A safe in-page remount builds the fresh asset namespace; the WebAssembly instance, WebGL context/canvas and audio context are retained. The original menu scheduler unwinds before parsed arenas/worlds and content GPU caches are released. **Remove plug-ins** also works after content-related startup failures. Storage denial/quota errors are reported by the import controls.

The file-list order determines precedence. New case-insensitive names are added. Existing names are replaced only when the package's `replaceFlag` is set; existing `.car`/`.mapinfo` definitions are protected, matching the intended policy in `macfileio.cpp`. We do not reproduce its apparent existing-reference/extension-index bugs. Use unique names for added cars/maps. Original `.txr`, `.ima`, original-name lookup and indexed paint variants remain in use. Names remain Mac Roman at the native boundary.

### Compatibility is not unlimited

This adds actual runtime package support, **not a claim that every historical third-party plug-in is playable yet**:

- Supported game slice: four-to-six-wheel cars and original magic physics, loop and point-to-point maps, selectable environments, all four gameplay modes, up to eleven AI opponents; original physics remains 75 Hz. Up to 64 selectable cars / 128 maps / 64 environments, including all 19 stock cars/maps and four stock environment choices. Original locks/hidden content still apply in original menus.
- Visual models use original `.mdl` records, parsed into the current provisional WebGL backend. A small JS definition bridge supplies renderer metadata; authoritative gameplay still uses the original C++ parsers/physics.
- `.txr` cached RGB/RGBA/luminance and DXT1/3/5 mip chains are validated and uploaded at their stored resolutions. S3TC is used when available **and the entire mip chain has one compressed internal format**. Many legacy files mix DXT levels with raw tiny tails: WebGL requires a uniform internal format, so those chains are decoded wholly to RGBA. A checked CPU fallback also covers missing S3TC support. **Every original mip level is preserved**. There is no 512px cap or mip regeneration on this path. `?forceRGBA=1` exercises the fallback.
- New uncached plug-in images support non-interlaced 8-bit PNG, 8-bit grayscale/RGB JPEG, RGB `.raw`, or the supported `.raw3d` first RGBA slice. Other PNG variants and unsupported GIF/PICT/TIFF/etc. fail explicitly rather than quietly borrowing stock art. See [PNG support and the Peugeot package caveat](PNG_TEXTURES.md). Missing material references follow the original `null.raw` fallback with warnings, not substitution for corrupt present images. **Unchanged base-package** uncached images use checked full-resolution offline fallbacks in manifest v7; original PICT importer parity remains unverified. Animated/3D/reflection rendering retains existing backend limitations.
- Original `asnd/mIMA` and 16-bit PCM AIFF audio are decoded on demand in the browser; RIFF/WAV uses browser decoding. Other codecs are unavailable and reported through audio status. The mIMA interpretation remains independently inferred, not SDK-executable validated.
- Unsupported/invalid required content can reject the entire plug-in startup. No replay/network/challenge/progression/full-renderer parity is implied. A real third-party sample should be tested before claiming compatibility with it; current automated coverage uses a synthetic original-format plug-in.

Resource limits: 16 selected plug-ins, 128 MiB each / 256 MiB combined in the browser; native packages at most 512 MiB, directory at most 32,768 slots, decoded entry at most 128 MiB, raw decoded cache 256 MiB. Texture dimensions at most 4096² with a 96 MiB decoded mip budget; models at most 100,000 triangles, expanded geometry 128 MiB; bounded scene/draw counts. Bounds tests are not exhaustive fuzz/sandbox certification.

Plug-in file bytes **and order** contribute to the effective source SHA. Local PB/profile and menu-option storage use separate hash-qualified keys for plug-in sessions, leaving stock saves untouched. Returning to the base game restores its existing save. These are local informational times, not verified leaderboard records.

## Profiling loading

Open **Browser tools → Loading profile**. **Download timing report** saves local JSON; nothing is sent automatically.

The report includes:

- Wasm fetching/compilation/instantiation and WebGL/shader initialization.
- HTTP header/body timings and bytes, plus Resource Timing cache/transfer information where available. Local HTTP timing can include server/filesystem/browser scheduling; it is not labelled pure network time.
- IndexedDB/File reads, package validation/mount, Wasm allocation/copy, plug-in hashing.
- Native archive decompression time, entries, compressed/uncompressed bytes.
- Renderer metadata/model parsing, vertex expansion, original road/map setup, scene registration.
- Texture/mesh upload submission timings; native cached-texture fallback decode time, compressed/RGBA mip counts and submitted bytes.
- First published menu frame; loader-ready wall time and navigation-to-ready time; heap capacity where available.

**Do not sum all stage totals:** operations can overlap/nest. Totals continue accumulating for later demand loads/audio; `wallMs` stops at loader-ready. Native decompression is also included in broader asset-read/preparation timings. GPU calls normally measure **CPU submission**, not completion. `?profileGPU=1` adds `glFinish` boundaries to texture/mesh uploads; these synchronized measurements intentionally perturb loading and are not normal-play performance figures.

On a cache miss, default package mode fetches the complete ~204 MiB base archive into memory, then decodes only used entries. The successful read is now stored as a hash-qualified IndexedDB Blob; subsequent reloads use that local copy without an archive HTTP request. Cache failure is reported but does not stop play. **Base archive cache → Use local base file and reload** can instead ingest an existing `data.redplug` directly from your computer; its SHA-256 must match the expected stock base package. It is not uploaded. Clear-cache is separate from plug-in/profile removal; the next reload then fetches the archive again. It also prepares renderer metadata for the supported catalog and uploads the initially selected track before displaying the menu. This is correct package functionality, **not an optimized streaming implementation**. Range/Blob-backed reads, avoiding mount copies, deferring track/catalog preparation and reducing GPU submission cost should be evaluated using the report. Merely switching to compressed GPU textures does not prove the entire startup is faster.

`?packages=0` retains the generated-bundle path as a diagnostic/control when no plug-ins are active. It has different world-texture resolution/mipmap preparation, so it is not an apples-to-apples visual-fidelity speed comparison. Active saved plug-ins force package mode.

## Reproduction

```sh
./scripts/build_web.sh  # includes assets/data.redplug; serve only build/web
python3 tests/make_plugin_fixture.py
node tests/packages_test.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_packages.cjs
build/native/redplug_runtime_test data.redplug
```

The ignored synthetic fixture adds a new car/model, a DXT texture/mip chain, a loop track and original-format audio. Browser tests select these through the original menus, actually accelerate a human car, test native compressed and CPU fallback paths, preserve stock saves/locks, exercise failed texture recovery and remove persisted plug-ins. Native stock coverage decodes all 1,623 entries, parses 108 definitions and validates/decodes every cached texture/mip chain. Legacy bootstrap tests remain as controls.


## Black-texture and slow-load regression follow-up

The first package build incorrectly mixed compressed and uncompressed GPU internal formats across mip levels. **951 of the 1,002 stock `.txr` files have mixed formats** (typically raw 2x2/1x1 tails after DXT larger levels). This can produce incomplete WebGL textures that sample black **without a GL error**. Fixed by choosing the upload format for the entire chain. `browser_texture_mips.cjs` now tests actual stock road/body pixels, matches automatic uploads to forced RGBA, and samples the original raw tail under heavy minification. On the broken build the road sample was `[0,0,0,255]` versus `[142,137,140,255]` for forced RGBA; the corrected paths match. Previous synthetic-texture/GL-error tests did not catch this.

A supplied Safari report showed **347.434 s** to loader-ready, including **337.551 s reading the 214,022,786-byte HTTP body**, after only 69 ms waiting for headers. The observed delivery rate was about **0.63 MB/s (~5 Mbit/s)**. Package mount was 228 ms; archive decompression was 120 ms cumulatively. Resource Timing showed an HTTPS/Tailscale-facing endpoint, not direct loopback. This isolates the long wait to HTTP body delivery (server/filesystem/proxy/tunnel/browser path), **not package decompression**; the report alone does not identify which layer limits throughput. A physically local workspace does not establish that the browser uses a direct loopback connection.

The full-archive fetch introduced a large first-load regression on that path. Caching avoids repeating it; a verified local File bypasses it. First-time network loading still transfers the full archive—range/streaming reads remain future work. The status now reports archive body-read progress explicitly, and the timing report identifies HTTP versus IndexedDB archive origin. No first-load throughput fix is claimed.


### Drag-and-drop verification (milestone 26)

Pure validation tests cover magic/directory truncation, unsafe/duplicate asset names, overlaps/ranges, filename extensions and size/count bounds. Real-browser tests drop a package onto the canvas and verify its native car/track catalog without navigation, append/update precedence and concurrent IndexedDB installs, invalid/denied-storage preservation, race cancellation/confirmation, no HTTP uploads and original-menu return. Existing file-picker package tests still cover protected definitions, original textures/audio/physics, scoped profiles, bad-codec recovery and removal. Native CTest is 32/32; no C++ physics changes were needed.


### In-page activation (milestone 28)

Drop appends/updates; the picker replaces the whole list; **Remove plug-ins** restores the base game. All three paths return to the original main menu without browser navigation or Wasm reinstantiation. Race cancellation leaves that race paused and its namespace unchanged. Confirming ends it; this is **not** a mid-race physics/asset replacement. Menu background recordings and current session ghosts are discarded because their numeric asset references belong to the old namespace. Saved progress, PBs, ghosts, preferences and controls retain their existing content-hash namespaces; returning to stock restores stock saves.

Imports serialize with menu/renderer handoffs, including control-binding capture. Shaders and platform event listeners/timers are reused, while parsed definitions, road/world state, geometry/textures, UI bindings and decoded audio caches are rebuilt. A cached base archive avoids another HTTP transfer. An activation/catalog failure remounts the last working content set and rolls back persisted files; rollback never overwrites a newer cooperating IndexedDB writer. Unsupported content discovered **later**, during lazy car/track/texture loading, still fails explicitly and can be removed through Browser tools. Arbitrary plug-ins are not fully preflighted or guaranteed playable.

The loading report retains initial startup timing and adds cumulative **in-page package activation** timings; native decompression counters describe the current mounted namespace.

Verification: `tests/browser_drop.cjs`, `tests/browser_packages.cjs`, and `tests/browser_live_plugins.cjs` cover unchanged document/runtime/canvas/audio identity, actual plug-in human driving, same-name updated definitions, hash/save scopes, repeated install/removal, active-race confirmation/cancellation, active background replay teardown, activation/storage recovery and concurrent-writer preservation. No uploads or repeat Wasm/base-archive HTTP reads are made in the cached browser regression. `menu_runtime_test data.redplug` also checks cooperative cancellation from map selection, a pending car preview and a suspended race under sanitizers.

Milestone 30 adds bounded live JPEG texture decoding, including the supplied Audi R8 package; see [JPEG_TEXTURES.md](JPEG_TEXTURES.md).
