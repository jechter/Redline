# Redline — WebAssembly port

Original Redline sources, with a work-in-progress browser port. **The current build is an early local race—not the complete restored game.** The full stock catalog (19 cars, 19 track definitions and four selectable weather environments) is now discovered directly from the package; original locks and hidden challenge entries remain intact. Cars can race in either direction using the original tire, suspension, drivetrain, controls, road/scenery collision and checkpoint/lap routines at 75 Hz. Add one original-AI opponent, or watch an AI demo. Rendering uses C++/WebGL 2 and the original vector/matrix code; the original file API/parser supplies the runtime definitions.

## Direction: restore the original game

**Fidelity takes priority over new features or redesign.** The original C++ font, gauges, race HUD, pause/results and escape displays now run in the browser; the redesigned HUD has been removed. The original main menu, Quick Race, Time Trial, Challenges, About credits and supported Gameplay/Audio options now run by default. The external browser sidebar is hidden diagnostic tooling (F2 / Browser tools). Browser adapters should preserve original assets, layout and behavior; current rendering/audio approximations are provisional. See [the fidelity-first direction and UI source audit](docs/FIDELITY.md).

For a Docker Desktop installation on the same Mac as the browser, an optional [localhost-only preview helper](docs/LOCAL_PREVIEW.md) bypasses Tailscale for game traffic without recreating containers.

Original rain/snow, lightning, layered stencil headlights and light sprites are now connected; see [weather/lights status and caveats](docs/WEATHER_LIGHTS.md).

See [the full content catalog, original visibility rules and remaining weather/rendering limits](docs/CONTENT_CATALOG.md).

After a race, its recording now plays behind the original menus, with automatic camera views. Toggle it in **Options → Video → Play Background Replays**. [Background replay scope and checks](docs/MENU_REPLAYS.md).

All four original gameplay choices—**Simulation, Arcade, Turbo Arcade and Strict**—are enabled in Quick Race and Time Trial. [Mode behavior, separate records and ghost compatibility](docs/GAMEPLAY_MODES.md).

Multiple opponents are enabled through the original menus: **five AI normally, eleven with Gameplay Options → Allow big races**. See [AI grid details and verification](docs/AI_GRID.md).

The original driver model, animated arms and steering wheel are restored; see [driver fidelity/checks](docs/DRIVER.md).

Original full throttle, manual gears, camera modes, standard gamepads and the original Controls rebinding screen are enabled. See [input defaults, transmission setup and device limitations](docs/INPUTS.md).

See [Time Trial, Challenges, About and local-progress details](docs/MENU_MODES.md). Challenge demonstrations and Time Trial ghosts/best-lap replays are now enabled; see [replay behavior, storage and fidelity limits](docs/REPLAYS.md).

## Packages and loading diagnostics

The default build now reads the **original `data.redplug` at runtime**, including its stored texture mip chains, rather than relying solely on converted assets. Drop `.redplug` plug-in files anywhere in the browser window to load them without reloading the page; an active race asks permission to end and return to the original menu. Files remain local, and existing plug-ins are retained. The **Browser tools → Redplug plug-ins** picker/removal controls are also available. Supported new cars/tracks/environments join the original menus; this is not yet universal historical plug-in compatibility. Uncached plug-in PICT/TIFF and unsupported PNG variants, broader modes and full renderer/audio parity remain unsupported; failures are explicit.

Common 8-bit, non-interlaced plug-in PNG textures now load directly, including the tested Peugeot 206 WRC package. [PNG support, exact-pixel checks and missing dirt-wheel artwork](docs/PNG_TEXTURES.md).

The base archive is cached locally after its first successful read. **Base archive cache → Use local base file and reload** can bypass that first HTTP transfer using your original `data.redplug`. Mixed compressed/raw mip chains use whole-chain RGBA for WebGL completeness, preserving the original levels.

**Browser tools → Loading profile → Download timing report** separates file reads, archive decoding, CPU preparation and upload submission. `?profileGPU=1` adds synchronized GPU measurements (slower). See [package compatibility, import instructions and profiling caveats](docs/REDPLUG.md).

## Build the browser preview

Requirements: Git LFS, CMake 3.16+, a C++17 compiler, Python 3.10+, Pillow, ImageMagick (`magick` or `convert`, for original PICT images), Node.js (included with typical Emscripten SDK setups), and Emscripten. Tested here with Emscripten **3.1.69**, Clang 19/21, CMake 4.2.3 and Pillow 12.1.1 on Linux ARM64. No Mac SDKs are needed. Emscripten must be on your PATH (`emcmake` and `em++`).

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

Open <http://localhost:8080>. Use the original **Quick Race** flow: select map/direction/laps → gameplay mode → car/paint → opponents → race. Arrows and Enter navigate; Esc goes back. Original challenge locks remain in place (the Mini is initially available); completing Challenges now earns the original medals/unlocks, saved locally on this browser. Unsupported choices are visibly disabled: the package catalog now includes all 19 cars/tracks and four weather choices, with all four original gameplay modes and up to five AI opponents normally or eleven with Allow big races. The original Quick Race menu shows six normal courses; hidden challenge definitions and locked/secret cars retain the original restrictions. The original options support units, HUD transparency, guide signs, sound volume and interface sounds, saved locally when storage is usable.

**F2 / Browser tools** exposes diagnostics, including all 19 stock cars/maps, one/three-lap races and AI demos; `?diagnostics=1` opens the diagnostic studio directly and `?race=1&demo=1` starts a demo. These are test tools, not replacements for the original menu. In a race, **W/↑** accelerates, **S/↓** brakes, **A/D or ←/→** steers, **Space** is the handbrake, **Shift** is original full throttle, **E / Z (or Q)** shift up/down in manual transmission, **L** toggles lights, and **P** pauses. Select manual in original **Options → Gameplay Options**; rebind in **Options → Controls**. The original mode-specific human/assisted-AI physics and fixed 75 Hz cadence are unchanged.
Car studio/track inspection remains available: drag to orbit, scroll/pinch to zoom, shift-drag to pan. In the track inspector, use **Focus contact pin** and the slider to inspect the original road-contact routine. A recent browser supporting WebGL 2 is required. Track geometry/textures load on demand and share a page-local GPU cache. Original cached textures now retain their stored resolution and mip chains; S3TC uploads have a CPU RGBA fallback. A few uncached base images still use converted fallback pixels. The explicit `?packages=0` generated-preview control retains its older mip cap. The generated fallback bundle is ~112.9 MiB; deployment now additionally includes the ~204 MiB original package, with the other track and audio demand-loaded instead of downloading the full 214 MB package. Audio is fetched separately only after sound is enabled; generated audio adds about 9 MiB to the deployable bundle. Asset generation remains an offline build step. Changing tracks restarts a running race; failed downloads retain the prior track and can be retried.

**Rendering:** opaque texels in alpha materials now write depth, while soft-alpha triangles are sorted globally back-to-front. This fixes inner wheel faces showing through the outer rim/sidewall without changing wheel transforms. Explicit alpha-test and force-opaque face flags are preserved.

**Lighting and road effects:** environment-directional lighting, original model/wheel stencil shadow volumes and original tire skid strips are connected. The soft contact-blob substitute has been removed. Collision sparks use the original emission scaling, crossed quads and alpha blending. See [shadow/spark verification and remaining renderer caveats](docs/SHADOWS_SPARKS.md). The Presentation panel can toggle these effects; skid marks persist until buffer eviction/reset or disabling them.

**Original in-game UI:** the authored font, gauge faces/pointers, gauge selection, overview, race text, countdown, pause, results and escape displays run from the original C++ routines through a narrow WebGL drawing adapter. The canvas uses the original default 4:3 proportions; the default speedometer is MPH, as in the stock config. **Esc** opens the original Exit/Cancel/Retry display; use arrows and Enter. Exit returns to the original main menu for menu-started races. The former DOM/canvas HUD and pedal bars have been removed. Original exhaust/tire smoke, dust and collision sparks use a separate cosmetic random stream; the Presentation panel can disable them. Click **Enable sound** (or press **M** while racing) to unlock original engine/hall, skid, wind and crash samples. Volume and mute are explicit; audio stops on pause, focus loss and leaving the race. Horn/turbo/music and exact legacy mixer parity are not restored.

Race choices and clean human-driven personal-best laps are saved locally on this browser/origin. Times are separated by car, track, direction and opponent setup; AI demos do not qualify. The **Local profile** panel reports storage failures and can clear only Redline’s saves. This is not a verified leaderboard or restored original progression. Explicit URL choices override saved settings; reloading normally returns to the original main menu rather than automatically driving. Original-menu preferences use a separate, source-bound local save; unavailable/corrupt/unknown storage is not overwritten.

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
- `browser/`: WebGL renderer, browser platform adapters and optional diagnostic tools.
- Local-race limitations: up to eleven optional AI opponents, full stock catalog plus compatible added plug-in content; no multiplayer or full rendering/audio parity yet; background replay cameras are connected, while broader playback/camera polish remains separate; original challenge progression is browser-local. Model-only buildings remain visual-only, as in the original loader; solid map entities use their original boxes. Race timing excludes the five-second countdown; individual laps start at the start-line crossing. Focus loss/tab hiding pauses the simulation. Under overload, bounded catch-up drops excess wall time rather than changing the physics step.
- `tools/asset/`: bounded decompressor, checked disk readers, dependency audit and preview-bundle builder.
- `tests/`: native, wasm-compatible core/decoder tests and browser smoke test.
- `build/`: ignored generated output. Never commit generated textures/meshes alongside the source data.

`game.xcodeproj` still documents the historical build and sibling SDK/packer layout. The portable build does not use it. SDK reference files remain outside this repository. Original game/code/data rights are not changed by this port; see the original notices and `packer/README.md` for packer provenance. Review redistribution rights before publishing a hosted game.


## Gameplay regression tests

`./scripts/build_web.sh` runs stock integration tests after generating the bootstrap. `./scripts/test_runtime_wasm.sh` runs the same suites in Node and compares native/wasm traces. With the HTTP server running and Playwright installed:

```sh
NODE_PATH=/usr/local/lib/node_modules node tests/browser_replays.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_inputs.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_driver.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_grid.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_gameplay.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_background.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_drop.cjs
# Generate the controlled ghost fixture before browser_ghosts.cjs:
mkdir -p build/proof
build/native/replay_runtime_test data.redplug build/proof/fixture-personal-ghost.redlog
NODE_PATH=/usr/local/lib/node_modules node tests/browser_ghosts.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_modes.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_lightmaps.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_weather.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_content.cjs
python3 tests/make_plugin_fixture.py
NODE_PATH=/usr/local/lib/node_modules node tests/browser_packages.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_live_plugins.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_texture_mips.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_shadows.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_jpeg.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_archive_cache.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_menus.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_menu_failures.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_smoke.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_tracks.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_directions.cjs
node tests/profile_test.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_profile.cjs
# Extended real-time AI full-lap/finish/reset acceptance (~85 seconds):
NODE_PATH=/usr/local/lib/node_modules node tests/browser_race.cjs
# The same real-time acceptance on High Speed Loop:
REDLINE_TRACK=1 NODE_PATH=/usr/local/lib/node_modules node tests/browser_race.cjs
# Reverse High Speed Loop:
REDLINE_TRACK=1 REDLINE_REVERSE=1 NODE_PATH=/usr/local/lib/node_modules node tests/browser_race.cjs
```

Full-simulation lap fixtures use a conservative test-only controller, not replacement force equations or teleports. The browser has no test speed cap. Native/wasm AI trajectories are bounded regressions, not lockstep/replay parity claims.
