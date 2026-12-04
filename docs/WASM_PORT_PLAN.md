# Redline → WebAssembly port plan

Full stock catalog/environment status: [CONTENT_CATALOG.md](CONTENT_CATALOG.md).

Runtime original-package/plug-in loading and profiling: [REDPLUG.md](REDPLUG.md).

Implementation progress: [runtime/parser/road-contact milestone status](PORT_STATUS.md). The original plan below remains the roadmap, not a claim that every gate is complete.

## Current author direction

Restore original presentation and behavior, not a redesigned game. [FIDELITY.md](FIDELITY.md) supersedes prototype feature-expansion priorities and records the original UI source paths. Milestones 13–14 restore original font/text, gauges, in-game HUD and supported original main/selection/options flows. Audit renderer/audio fidelity and remaining original UI/services before more tracks or custom presentation work. Existing approximate browser effects are temporary backends, not reference targets.

## Recommendation

Keep the original C++ game and simulation. Replace its operating-system and proprietary-library integrations with a small portable platform layer, and port its renderer to WebGL 2. Use Emscripten + SDL2 + CMake, initially single-threaded. Make **one original car driving on one original track in a browser** the first playable target, not a fully restored main menu or multiplayer.

Do not rewrite the game in JavaScript, replace its vehicle physics with a generic physics engine, or attempt to emulate all of Carbon/AmbrosiaTools. Those approaches increase scope and risk losing the original handling.

This is a source review and implementation plan, not a successful build or proof of browser performance. No game code has been changed or SDK code copied. Package decoding has now passed full-archive compatibility tests (see `tools/asset/README.md`); binary asset parsing, visual parity, and simulation equivalence still need executable tests.

## 1. What is here

- Approximately 33,167 lines across `source/*` (including headers and the `roads~.cpp` backup).
- A C-style C++ engine using global state, linked-list entities, custom vector/matrix math, custom parsers, and a custom asset reference table.
- An Xcode project targeting PowerPC/i386 and OS X 10.3/10.4-era APIs. The prefix header silently supplies Carbon and Ambrosia declarations to translation units.
- `source.zip` is a historical snapshot, not another source tree to compile. `roads~.cpp` is not the active road implementation. Build from an explicit source list, guided by Xcode's Sources phase; do not glob every source file.
- `data.redplug` is present at the repository root in Git LFS.
- SDK reference materials are outside Git at `/persistent/redline-reference/SDKs/` in this workspace. They must not be required by the new build or redistributed.

### Packer dependency recovered

The subsequently uploaded `packer.zip` supplies all four files referenced by Xcode outside the original uploaded directory. Following the author's permission, its five source files (including `main.c`) are now imported unchanged at repository-local `packer/`; the full reference extraction remains at `/persistent/redline-reference/packer/`. Historical Xcode paths below refer to the old sibling-folder layout:

- `../packer/compress.h`
- `../packer/LZRW.H`
- `../packer/LZRW3-A.C`
- `../packer/port.h`

`macfileio.cpp` uses their `xcompress` interface to decompress package entries. The supplied `LZRW3-A.C` explicitly declares its implementation public domain. The author confirmed ownership of the other packer code and authorized importing it. Original notices and an import-provenance README are retained in `packer/`; the historical source import is not yet a portable decoder. Its `port.h` assumes a 32-bit `unsigned long`, which is not true on this 64-bit Linux host; normalize types and allocation/alignment assumptions before testing. The portable diagnostic decoder now successfully decompresses every nonempty package entry and matches the original decoder byte-for-byte; see `tools/asset/README.md`. Do not assume package payloads are zlib just because network packet compression uses zlib.

## 2. How the game works

### Startup and control flow

`source/main.cpp` sets up a Carbon nib/menu and Apple-event handlers, enters the application event loop, and invokes `Init()` and `InterfaceMainLoop()` when the application opens.

`source/initexit.cpp::Init()` initializes, in order, system services, the asset table, config, transparency, logging, networking/version checking, screen, local discovery, splash rendering, music, input, and sound. It then loads `test.font`, the showroom environment, and the interface. It also checks legacy data checksums. Startup currently includes a spin wait and animated fades.

`source/interface.cpp::InterfaceMainLoop()` builds the in-game OpenGL menu: Quick Race, Time Trial, Multiplayer, Challenges, Options, About, Quit. The background is an actual recorded replay, not a static picture. Menus invoke nested selection, animation, race, and replay loops. Most visible UI is custom-drawn, so replacing the Carbon menu bar does **not** require replacing the entire game interface.

`source/gameinitexit.cpp` loads race/map/environment definitions, constructs cars and scene objects, initializes race state, starts races/replays, and tears them down. `RunGame()` synchronously loops over `GameFrame()` until the race ends, then handles results/replay/restart and returns to the interface.

### Data model and simulation

- `entities.cpp/.h`: circular linked list of `tGameEntity` objects; position, velocity, orientation matrices, render/physics/control types, local/remote authority, and pointers to physics/sound state. This is not a modern ECS and does not need to become one.
- `vectors.cpp/.h`: engine vector/matrix operations. Preserve coordinate conventions and overloaded operators during the initial port.
- `carphysics.cpp`: suspension, dampers/sway bars, wheel contact, engine/drivetrain/clutch/gears, aerodynamic and road forces, vehicle integration, effects, and race statistics. It selects simulation, simplified arcade/turbo/AI handling, or special flying-car behavior.
- `tire.cpp`: Pacejka-style longitudinal/lateral tire force calculations and combined slip.
- `collision.cpp`: road/ground and entity contact, collision boxes and impulses; includes gameplay feedback such as sound, particles, and force feedback.
- `roads.cpp/.h`: binary road paths and road-type cross sections are converted to render/contact geometry. Surface definitions control grip, bumps, skid audio, tracks, and effects.
- `ai.cpp`: road/racing-line following, anticipatory steering/braking, opponent avoidance, and catch-up behavior.
- `controls.cpp`: converts player/AI inputs into throttle, braking, steering, gear changes, camera and game commands. `maccontrols.cpp` is the hardware-specific input/force-feedback side.
- `challenges.cpp`, `carselection.cpp`, `mapselection.cpp`: progression, race configuration, and selection UI. Some challenge/time-record flows touch tracker services and need offline behavior.

**The fixed simulation rate is 75 Hz**, defined by `kFPS` and `kFrameTime` in `gameframe.h`. Do not change this to match a 60 Hz display.

`GameFrame()` performs motion, collisions, lap/checkpoint checking and state sending, controls, sound, physics, particles, state receiving, ghost updates, force feedback, camera updates, conditional rendering, frame-count advancement, and OS polling. This ordering is significant: preserve it before optimizing. Physics currently has dependencies on rendering, audio, input and networking, so extracting a testable core requires seams rather than just compiling a few numerical files.

`CheckFrameTime()` and `CheckTimeSkip()` use wall time to decide rendering and spin-wait when ahead. This scheduling cannot remain as-is in a browser.

### Rendering

`renderframe.cpp` assembles sky, scene objects/cars, road, tire tracks, stencil shadows/light cones, sorted transparency, light sprites, particles, flares, and HUD. `rendercar.cpp` handles vehicle detail and ghost appearance. `environment.cpp`, `sky.cpp`, `lights.cpp`, `stencil.cpp`, `tracks.cpp`, and `particles.cpp` contribute world state/effects.

The renderer uses desktop fixed-function OpenGL, including immediate-mode drawing, matrix/attribute stacks, lighting/materials, fog, alpha testing, texture combiners and generated coordinates. Models also use client-side vertex arrays and Apple vertex-array extensions. `screen.cpp` contains GL setup, projection and effect textures; `macscreen.cpp` owns AGL/window creation and desktop capability checks.

`text.cpp` draws texture-atlas fonts and formatted strings; `interfaceutil.cpp` draws and drives menus and dialogs. These should ultimately use the same new 2D batch renderer rather than a separate browser UI rewrite.

### Asset loading

`fileio.cpp` exposes numeric `tFileRef` references and lazily loaded/parsed asset buffers. Names are case-insensitive, limited to 32 bytes including termination, and resolved across the package/loose-file namespace. `FileGetReference()` tries `name.txr`, then `name.ima`, then the original name. Preserve that lookup order: many callers request a source image or sound name but actually receive a cached texture or compressed sound.

`macfileio.cpp` currently handles HFS locators, bundle/plugin enumeration, package indexing/decompression, writable config creation, and writes. The public file API can largely survive while these internals change.

`parser.cpp` maps textual definitions into structs and resolves named dependencies to `tFileRef`. Models (`.mdl`), roads (`.road`), texture caches (`.txr`), and replays (`.redlog`) contain binary data. Existing code includes endian conversion; it must be made explicit and validated rather than removed on the assumption that everything is native-endian.

`textures.cpp` supports cached textures and raw images; `mactexturesimport.cpp` uses QuickTime to import images and URLs. There is already a DXT3 decompression fallback in `S3Decompression.cpp`, but it needs correctness and provenance review, particularly byte order/alpha behavior.

### Audio, persistence and networking

`sound_ST.cpp` wraps Ambrosia Sound Tool. It loads `.ima` assets and adjusts looping sources for engine RPM, tires, wind, horns, impacts, distance, panning, pitch/Doppler and priority. Replacing it with simple one-shot WAV playback would lose important behavior. The exact `.ima` container/codec needs inspection; the extension alone does not prove a standard WAV layout.

`music.cpp`'s old tracker-player calls are largely commented out. iTunes integration is instead present in Mac system/notification code. Neither is required for the first playable port.

`config.cpp`, `writeout.cpp`, `macfileio.cpp`, and `log.cpp` handle preferences, progression, personal records and replay export. Configuration is text-based; replay files are built from serialized game metadata and physics packets.

`network_NT.cpp` wraps Ambrosia Network Tool, queues packets and compresses some using its indirect/zlib interfaces. `networkphysics.cpp` handles state compression, exchange, correction and replay/ghost packet playback. `tracker.cpp` uses Reggie services for discovery/chat/version/records; `maclocaltracker.cpp` uses Bonjour. **Replay depends on packet formats but not necessarily on a live network**, so do not simply remove `networkphysics.cpp` to get an offline build.

## 3. Direct inspection of the supplied package

Read-only inspection of the header/table, without using SDK code or decompressing assets, found:

| Property | Observed value |
|---|---:|
| File size | 214,022,786 bytes (~204 MiB) |
| SHA-256 | `ecd95f91ec9ecdee45de2af44a5f79650c1d32e35f9260effc41ed8d282a5379` |
| Magic | `R3Dl1n3` followed by NUL |
| Declared table slots | 2,671 |
| Nonempty entries | 1,623 |
| All-zero unused slots | 1,048 |
| Sum of nonempty uncompressed sizes | 617,921,798 bytes (~589 MiB) |
| Sum of nonempty packed sizes | 213,306,934 bytes |

The header is 24 bytes, with big-endian 32-bit fields. Each table slot is 268 bytes: offset, unpacked size, packed size, and a 256-byte name. Every nonempty entry's packed range is inside the file and after the table. Names are unique under case-insensitive comparison and at most 31 characters. Those initial checks established structural plausibility. Subsequent M0 tooling decoded every nonempty entry, checked exact decoded lengths, recorded SHA-256 hashes, and matched every result against the original decoder. Legacy game checksums remain unverified.

Content counts include 1,002 `.txr`, 350 `.mdl`, 46 `.ima`, 43 `.ent`, 19 `.car`, 19 `.mapinfo`, 7 `.road`, 7 `.redlog`, and 12 `.sredlog`, plus definitions, images, raw textures and historical/unused files. The archive includes `test.font`, `showroom.senv`, `bullit.redlog`, and cached logo/splash textures needed by startup.

A safe new indexer must handle unused slots explicitly. Do not allocate/decompress the entire archive at startup: its unpacked total is already ~589 MiB, before parsed geometry, audio, GPU textures and temporary buffers. The archive contains historical/debug files too; eventual browser bundles should contain the dependency closure of playable content, not every original entry.

## 4. Target architecture and replacement decisions

| Existing integration | Proposed replacement | First milestone scope |
|---|---|---|
| Carbon main/event loop, AGL window | SDL2 window/events + Emscripten browser callback | Canvas, resize, keyboard, visibility |
| Global Carbon/Ambrosia prefix header | Explicit standard headers and small owned platform types/functions | No proprietary include paths |
| `NewPtr`, `DisposePtr`, size queries, block moves | Owned allocator wrapper over standard allocation with recorded sizes, `memmove` | Preserve size/resize semantics and audit callers |
| HFS/bundle/plugin file locators | Portable package index + virtual filesystem backend | Read original data; writable user namespace |
| `xcompress` package decompression | Verified, licensed LZRW3-A decoder or offline conversion | Decode original assets before rendering work |
| Fixed-function OpenGL | Small GL-compatibility facade implemented with WebGL 2 shaders/batches | Opaque textured road/car + 2D text |
| QuickTime image import | Offline conversion for legacy PICT/TIFF, portable image decoder for standard runtime images | Prefer existing `.txr` cache |
| DXT uploads | S3TC extension when available; tested RGBA fallback | No required compression extension |
| Ambrosia Sound Tool | Owned voice mixer using SDL audio; decode legacy audio offline or port a licensed decoder | Mute first, then engine/skid/impact loops |
| HID Utilities/ForceFeedback | SDL keyboard/controller input, browser Gamepad support | Keyboard first; force-feedback no-op |
| Network Tool/Reggie/Bonjour | Explicit offline implementations; later browser networking | No startup network or tracker waits |
| Preferences/replay output | Emscripten IDBFS + import/export UI | Defaults, settings, progression persist |
| AppleScript/iTunes, Cocoa notifications, auto-updater | Omit; browser-appropriate optional hooks later | Not built |
| SDK debug/error/queue helpers | Small independently written equivalents | Console errors and fatal-error UI |

### Rendering migration strategy

Use WebGL 2 as the baseline, not WebGPU. Preserve call sites where useful through a deliberately limited compatibility facade, but implement only the states Redline actually uses. An immediate draw adapter can accumulate vertices and triangulate quads into streaming VBOs; static model/road geometry should become indexed VBO/VAO data. Centralize matrix/material/fog/light state in a small set of shader variants. Implement push/pop state deliberately; silently ignoring state changes causes difficult visual errors.

Port in this order: textured unlit triangles and font/UI quads; opaque lit models/road; alpha test and sorted blending; fog and environment mapping; particles/skid marks; stencil shadows and light cones; reflection/blur/effect textures. **Rendering correction (author feedback, milestone 11):** the former tire inside-over-outside artifact is fixed globally using depth-writing solid alpha texels plus globally sorted soft-alpha mesh triangles. Wheel transforms are unchanged. Keep those transforms intact while improving shadows, lighting and skid marks; see `PORT_STATUS.md` for GPU regression tests and remaining intersecting/particle transparency limitations.

Emscripten's legacy-GL emulation flags may be useful for a bounded diagnostic experiment, but are not a promise that this engine will run unmodified: Apple extensions, client arrays, GLU image utilities, texture combiners, texture readbacks, and GL state queries still need inventory/testing. Avoid letting a temporary emulation path become the architecture.

### Browser lifecycle and timing

Introduce an application state machine: loading → startup → menu → selection → race → results/replay, with pause/error states. A browser callback owns event pumping and rendering. Separate one simulation tick from render scheduling, keeping the original tick ordering and **1/75 second** delta. Accumulate elapsed monotonic time and run the due ticks, then render once. Bound catch-up work and expose diagnostics; pause/reset accumulated time on tab suspension instead of simulating minutes on return.

Nested menu loops, fades, key-release waits, `RunGame()`, replay loops, startup waits and `SystemYieldTime()` must return control to the browser. Asyncify can temporarily preserve some call stacks if all blocking paths gain explicit yields, but it does not automatically make spin loops safe. Prefer explicit states for the durable implementation; a direct-race bootstrap bypasses much of the UI initially.

Browser fullscreen and audio activation require a user gesture. Provide a visible Start button and useful progress/error reporting. Clear held keys and pause on focus loss. Handle resizing/device pixel ratio, gamepad disconnects, audio suspension, and WebGL context loss. Keep simulation state separate from restorable GPU resources.

### Assets, delivery and memory

1. Initially load `data.redplug` asynchronously before boot, then use synchronous in-memory indexed reads so existing parsers remain simple. Decompress individual assets lazily. Track package, decoded, parsed, temporary and GPU memory separately; avoid redundant JS/wasm copies where feasible.
2. Use this full-package mode for local correctness/debugging, **not** as the final download experience.
3. Build a deterministic offline asset tool with a manifest: canonical name, source package hash, offset/sizes, decoded hash/type, dependencies and generated output. Convert PICT/TIFF and legacy sound when needed without shipping Mac libraries. Preserve original package bytes in LFS; generated content should normally be a build/deployment artifact.
4. Produce a small bootstrap and track/car dependency bundles. Fetch missing bundles asynchronously before entering a synchronous load phase. Share common textures and prevent evicting buffers still referenced by parsed data.
5. Cache versioned bundles via browser HTTP caching/optional Cache Storage. Asset caching and user-save persistence are separate concerns. Test cache updates, quota failure and offline errors.

Start with wasm32 and memory growth enabled, but measure actual peaks before choosing limits. WebAssembly memory is not unlimited; mobile browsers can fail well below the address-space ceiling. Existing replay buffers alone reserve 20 MiB plus indexes and ghost buffers, and texture decoding may add substantial temporary memory. Do not preload all textures/sounds by default in the eventual browser release.

## 5. Portability/correctness risks to fix deliberately

- Replace implicit prefix-header dependencies throughout, including nominally portable modules such as `config.cpp`, `log.cpp`, `tire.cpp`, and `networkphysics.cpp`.
- Replace Mac scalar aliases/endian helpers with owned fixed-width equivalents. Decode disk data using explicit sizes, checked offsets and `memcpy` rather than trusting host struct layout/alignment.
- Assert serialized struct sizes where retaining old replay/asset layouts. Native 64-bit `long`/pointer sizes differ from the original 32-bit build and wasm32. `random.cpp` specifically uses `unsigned long` in TT800: pin its intended width and add explicit deterministic seed/reset support for tests. Do not expect native/browser bitwise physics determinism automatically.
- `gamemem.h` depends on allocation size queries and resize behavior, not just malloc/free. Audit `MemoryResizeBlock` uses before changing its semantics; a moving `realloc` is not a drop-in replacement for the existing expression macro.
- The parsers use unchecked strings, counts and array indexes; invalid file references can propagate into table indexing. Add bounds/overflow checks before supporting arbitrary user plugins.
- `FileInitIO()` calls an SDK `MemoryChecksum` for legacy stock-content checks. Obtain/verify its algorithm independently. Use SHA-256 for new delivery integrity, but do not claim it reproduces the legacy checksum. Treat compatibility and integrity as separate tests; do not silently disable a failure.
- Review existing third-party provenance already in the original import (for example decompressor/random code and bundled resources). Possession of source/data does not by itself establish public redistribution rights. SDK exclusion alone does not settle the game's asset/code licensing. Get approval before public distribution, and keep notices for replacement libraries.
- Old URLs/version/registration/lap-time services must not be contacted automatically by the offline port. Offline implementations must complete callbacks/status transitions rather than leaving menu/loading loops waiting forever.

## 6. Implementation milestones and acceptance gates

### M0 — Recover and prove the asset pipeline (first task)

- Obtain/replace the missing packer decoder with verified licensing; create a standalone package inspector/decoder with no SDK dependency.
- Add malformed/truncated-input tests and deterministic manifests. Validate all nonempty entry ranges and decoded lengths/hashes; inspect texture compression formats, image fallbacks and `.ima` headers.
- Decode representative car, track, model, font, texture, sound and replay entries. Check the full asset-reference closure for a chosen stock car/track; report missing dependencies.
- Establish legacy checksum behavior and inspect stock defaults and replay metadata.

**Gate:** reproducible decode of the actual package, including representative binary payload sanity checks. No renderer work depends on guessed asset formats. If obtaining the packer folder fails, investigate compression compatibility before promising a playable schedule.

### M1 — Portable build and browser bootstrap

- Add an explicit CMake source list and pin an Emscripten/SDL2 toolchain configuration; retain the old project as historical reference.
- Add `platform/` implementations for allocation, time, files, logging/errors, SDL window/input and explicit offline network/tracker behavior. Exclude Mac-only sources rather than compiling dummy Carbon headers.
- Remove proprietary headers from selected code paths, including shared packet/replay definitions. Add compile-time diagnostics and sanitizer-enabled native test targets where useful.
- Build a native diagnostic target alongside wasm from the same portable source where practical; native restoration is a debugging aid, not a release prerequisite.

**Gate:** browser canvas responds to input, reports loading/fatal errors, reads config/stock definitions, and has no proprietary include/link dependency or external service calls.

### M2 — First recognizable scene

- Implement basic renderer adapters/shaders and texture cache decoding.
- Draw a stock vehicle model, then a track and its scene objects, with camera movement and atlas text.
- Bypass splash/main-menu replay and drive a deterministic developer scene directly.

**Gate:** an identifiable original car/track renders correctly with correct texture colors, UVs, winding, coordinate transforms and depth. Capture browser screenshots and compare with an original-game capture when available.

### M3 — First playable offline race

**Current slice (milestone report 06):** the City build runs original 75 Hz vehicle/scenery motion, ordered checkpoints, lap/finish/reset and one optional original-AI opponent. All three cars complete automated full physical laps in native/wasm, including full-simulation fixtures and a repeated six-minute three-lap run without recovery. A real-time browser AI lap also passes. This meets the initial City automated gameplay slice; broader human/reference, track/mode/vehicle and game-experience parity still need acceptance. See `PORT_STATUS.md` for conservative test-controller limits and numeric-drift measurements.

- Split simulation tick/render scheduling; preserve 75 Hz and tick order.
- Enable steering/throttle/brake/gears, road contact, camera, checkpoints, race start/end and restart. Add AI only after a stable solo drive.
- Keep audio, network and optional effects disabled initially with explicit supported behavior.

**Gate:** drive a full lap without NaNs, falling through the road, runaway catch-up, or changed handling at different display rates. Automated fixed-input traces and a multi-minute repeated-restart soak test run in native tests and wasm.

### M4 — Restore the game experience

- Port menus/selection/dialogs to nonblocking states, including background replay and transitions.
- Restore audio voice behavior, transparency/fog/shadows/effects, time trials, ghosts, challenges, config/progression and replay import/export.
- Add controller mapping and resize/fullscreen/context-loss handling; hide unsupported Mac/device/service settings.

**Gate:** Quick Race, Time Trial and Challenges work offline; settings/progression survive reload; replays work without networking. Audio starts reliably after a gesture and does not leak voices between races.

### M5 — Ship a practical browser build

- Replace full-archive startup with validated dependency bundles and progress UI; profile CPU/GPU/memory/load time and tune batch counts, texture quality and cache lifetimes.
- Add CI browser smoke tests and deployment checks for wasm MIME type, compression, correct LFS hydration, asset hashes/cache versioning, and path handling.
- Verify current Chrome/Firefox/Safari on desktop; characterize mobile separately instead of assuming desktop memory/performance applies.

**Gate:** repeatable clean build from Git plus approved dependencies; measured startup/peak memory/frame time on named test devices; no SDK content or dependency in output; missing/corrupt assets produce understandable errors. Publish budgets after measuring M3, not from assumptions about old hardware requirements.

### M6 — Multiplayer (separate project after offline parity)

Browsers cannot directly use the original UDP/LAN/Bonjour stack. Replace matchmaking and transport, not just header names. Prototype WebSocket relay rooms for simplicity, or WebRTC data channels plus signaling/STUN/TURN when unreliable delivery/latency needs justify it. WebSocket head-of-line blocking can affect racing; measure it.

Preserve useful gameplay message concepts, but version and bounds-check a new explicit wire format. Review authority, correction, timeouts, compression and abuse resistance. Do not promise compatibility with original native clients: that would require a separately designed gateway/protocol bridge and its own tests. Online records/chat/update services also need replacements and operational ownership.

**Gate:** two remote browser clients finish a race under injected delay/loss/disconnection, with bounded correction and safe teardown. No dependency on retired services.

## 7. Testing strategy and order of work

- **Asset tests:** malformed headers, empty slots, offsets/length overflows, decompression lengths, canonical-name collisions, filename preference rules, model/road index bounds, texture mip sizes and known decoded hashes.
- **Simulation tests:** vector/matrix invariants, tire forces at zero/extreme load/slip, fixed-seed input traces, steering/braking/acceleration/collision and lap timing. Compare native and wasm with numeric tolerances and event sequences; packet replays supplement but do not prove deterministic physics.
- **Renderer tests:** diagnostic material/UV/alpha/depth/stencil scenes; stock car/track screenshots, transparency ordering, texture-channel tests, quality levels, context recovery.
- **Browser tests:** loading/progress/failure, responsive input, 60/120/144 Hz displays, tab suspension, no stuck keys, repeated race/menu transitions, persistence after reload, storage denial, gamepad disconnection and audio resume.
- **Reference evidence:** if the original Mac game can still run, record a stock lap and capture menus, car selection, shadows, rain/night/fog, audio loops and replay behavior. That gives a stronger parity target than code inspection alone.

**Immediate next action:** restore the original main menu, car/map selection and options through browser-safe scheduling. Milestone 13 now runs original font/gauge/race/pause/results/escape UI and removes the redesigned HUD. Keep using original source and assets; the browser diagnostic launcher is not the final menu. See `FIDELITY.md` and `PORT_STATUS.md` for scope and remaining adapter/reference work.


### Milestone 10 update

Initial original-simulation particle effects, racing instruments/minimap and gesture-unlocked original-sample Web Audio are implemented; see `PORT_STATUS.md` for bounds, decoder evidence and limitations. Cosmetic RNG is independent and effects on/off physics parity is tested. Continue with broader track/mode coverage and renderer/audio fidelity; defer the global tire cutout/depth correction as previously agreed.


### Milestone 11 update

The user approved tackling the previously deferred global mesh transparency/depth correction. It is now implemented and pixel-tested, with visible tire rim/sidewall occlusion corrected and wheel transforms unchanged. No simulation or record ruleset change. Lighting/shadows/skid marks remain the next presentation milestone; see `PORT_STATUS.md`.


### Milestone 12 update

Initial environment-directional lighting, approximate road-conforming soft car contact shadows and persistent original full-simulation tire strips are implemented and independently switchable. Native/wasm tests cover bounded strip lifecycle and effects/query physics-RNG parity; browser tests prove visible shadow/mark pixel changes and directional-normal shading. These are not restored stencil volumes or complete material-lighting parity. See `PORT_STATUS.md`; wider track coverage is next.


### Milestone 13 update

Original text, gauges/panels, in-game displays, background fade and escape selection now run via a narrow captured-GL WebGL adapter. The redesigned HUD has been removed. Native/wasm/browser and real-lap results tests pass; source reuse is not a pixel-identical original-Mac validation. Full menu restoration is next, ahead of content expansion or presentation redesign.
