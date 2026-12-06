# Port status — racing, effects and depth-correct transparency

Author-directed priority: **restore the original UI and behavior, not redesign them.** See [FIDELITY.md](FIDELITY.md) for the UI source audit and new implementation order. Milestones 13–14 run the original in-game UI and supported main/selection/options flows. Original menus are now the default; the outside sidebar is hidden diagnostic tooling (F2).

Current implemented build: **Milestone 19** enables recorded challenge demonstrations and Time Trial ghosts/best-lap playback ([details](REPLAYS.md)). **Milestone 18** enables original Time Trial, Challenges/local progression and About ([details](MENU_MODES.md)). **Milestone 17** restores original precipitation, lightning, layered stencil headlights and light sprites ([status and caveats](WEATHER_LIGHTS.md)). **Milestone 16** discovers the complete stock catalog and connects weather/visibility with lazy graphics ([details](CONTENT_CATALOG.md)). **Milestone 15** adds direct original-package/plug-in loading and detailed loading profiles ([details](REDPLUG.md)). **Milestone 14** restores original menu flows (see latest section). **Milestone 13** restores original UI drawing and escape interaction (details below). **Milestone 12** adds directional environment lighting, approximate road-conforming car contact shadows and persistent original tire skid marks. **Milestone 11** fixes the global mesh transparency/depth pipeline, including the deferred tire sidewall/rim occlusion artifact, without changing wheel transforms or physics. Milestone 10 adds original particles, racing instruments and browser audio; Milestone 09 adds browser-local selections and eligible personal-best laps. Earlier sections retain historical milestone reports, not a complete description of today's build.

## Initial preview: working at that milestone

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

## Milestone 03 — original road compilation and contact

`source/roads.cpp` now builds into the portable runtime with its historical GL drawing function excluded. The original cross-section compiler, signed-clearance/ground-normal queries, road position/length/direction, racing-line interpolation and AI speed calculations are retained. The browser's **City circuit → Focus contact pin** panel exercises those routines directly; drag its along-track slider to inspect contact height, normal and surface. The green pin marks a real query result, not a sampled graphics mesh or guessed flat floor. This is still not simulated driving.

### Portability and lifecycle work

- Big-endian road records are decoded field-by-field into aligned host-native working copies. The original package/raw cache bytes remain unchanged; compiling a road twice cannot endian-swap it twice. Positive-infinity racing-line sentinels are preserved until the original compiler resolves them.
- Converted geometry and decoded road copies have separate allocation groups, cleaned before definition/raw caches on unmount. Geometry is keyed by road reference **and immutable road-type definition identity**: maps sharing a path but using different cross sections are recompiled correctly. Current surface-table bounds are checked even on geometry cache hits.
- Counts, zero-length segments, type indexes, drivable cross-section ranges, surface indexes and allocation budgets are validated before the old compiler runs. Segment search bounds its cross-section scans and normalizes invalid cached segment indexes rather than overflowing or reading past the extra border vertices.
- Converted records are zero-initialized, and the terminal allocation record receives a defined length/state instead of allocator garbage. No tire/vehicle equations or 75 Hz timing constants have been changed.
- `platform/road_world.cpp` supplies a small standalone diagnostic world's game globals. It must not be linked alongside the original `gameinitexit.cpp` when that module is ported; its globals will then replace this seam.

**Important API detail:** despite its name, `RoadGetYValue()` returns signed clearance/penetration, not an absolute ground Y value. For an upward-facing ground hit, the diagnostic computes ground height as query Y minus clearance. The old routine also handles horizontal boundary response and has an outside-region fallback; the probe explicitly requires an in-region, upward-facing hit rather than presenting that fallback as a real floor.

### Verification

- Native CTest **6/6 passed**, including flat-road and analytic sloped-road fixtures, position/length/normal checks, source-byte preservation, repeat compilation, invalid input and cleanup.
- A shared-path fixture switches narrow → wide → narrow cross sections and verifies that contact changes/rebuilds, rather than reusing the wrong geometry.
- All **7** resident `.road` files decode natively. All **19** stock map definitions compile their referenced paths and produce finite interior-centerline contacts; these maps use six distinct paths (the unreferenced `new.road` has no stock map selection here).
- Stock contact tests also include **3,800** deterministic near-road queries with invalid cached-index cases. Native tests pass under Clang 19 ASan/UBSan with leak checking.
- The full fixture/stock suites run as wasm under Node. **246 native/wasm samples** of clearance, normal, racing line and AI speed match within the test tolerances (`abs=0.001`, `rel=0.0001`); observed maximum absolute difference was **0.0000248**. This compares the two new builds, not a captured original Mac executable, and does not establish bitwise determinism.
- Browser smoke checks exercise the contact slider/pin, finite contact outputs and invalid-probe handling, alongside prior parser/render tests.

Reproduce with `./scripts/build_web.sh`, then `./scripts/test_runtime_wasm.sh` (now runs both runtime-definition and road suites plus `tests/compare_road_traces.py`). The stock integration sweep currently selects `daylight.env`; full weather/surface-mode coverage and original Mac reference captures remain to be added.

### Next

Port the original tire/car-force/contact integration, with explicit disabled presentation/network/FFB hooks and deterministic inputs. Audit other modules' raw-road reads so they use the native working-copy seam rather than interpreting big-endian cache bytes as native structs. Then separate simulation ticks from rendering and run them at the unchanged **75 Hz**. Checkpoints, respawn/AI edge behavior and a complete race lifecycle still need gameplay-level tests. The deferred tire/transparency issue remains unchanged.

## Milestone 04 — original vehicle physics, drivable solo prototype

Click **Drive prototype**. The Mustang, Mini and Diablo now drive on City Short Circuit with the original car/tire/control and road-ground-collision routines. W/↑ is gas; S/↓ is brake/reverse (original automatic behavior); A/D or ←/→ steer; Space is handbrake. R resets, P pauses. The original five-second start delay is retained. The renderer follows the real vehicle pose and uses the original wheel transform sequence for rolling, steering and suspension; no tire-sidewall orientation workaround was applied.

### Original code now executing

- `carphysics.cpp`: suspension, sway bars, engine/clutch/drivetrain, aerodynamics, force/torque integration and car motion.
- `tire.cpp`: original Pacejka-style tire model and low-speed slip behavior.
- `controls.cpp::ControlEntityUserInput()`: original digital input filtering, steering response, traction/brake behavior and automatic shifting. The old menu/network control loop is excluded from this target with `REDLINE_VEHICLE_LAB`.
- `collision.cpp`: original collision frame, ground contact/impulses and road-boundary response. The lab has a single vehicle entity and no instantiated scene props or other cars; their collision code is compiled but not yet part of gameplay tests.
- `environment.cpp::LoadEnvironment()`: original gravity/air-density defaults and environment/surface selection. This matters: those defaults are not necessarily stored in the environment text itself.
- `random.cpp`: original TT800 generator, with explicitly 32-bit portable words and deterministic seed/counter reset support. Test seeds use a specified LCG expansion rather than platform-dependent `rand()` initialization; this is not a promise of the original executable's random sequence.

`platform/vehicle_runtime.cpp` owns a solo entity/list, cloned mutable car arrays and input state. It follows the original motion → collision → control → force order, with matrix verification and fixed-step advancement. It does **not** call the blocking original `RunGame()`/main loop and does not claim complete `GameFrame()` parity: lap checks, network/replay packets, sound and particle processing are not active. The standalone frame/config/render globals must be replaced rather than duplicated when the remaining original session modules are ported.

### Deliberate seams and corrections

- Presentation-only sound/particle/skid-mark/FFB/text hooks are explicitly disabled in `vehicle_hooks.cpp`. Effects code may still update cosmetic state, but no SDK audio/input implementation is linked. Shared RNG consumption in a future restored effects/audio path needs review before multiplayer/replay determinism claims.
- Per-run tire coefficient/damage-direction state and input flags reset explicitly, so changing cars/restarting cannot inherit the prior car's hidden static state.
- Zero/nonpositive tire normal load now returns zero force, preventing the lateral curve's zero-load `0/0`; positive-load equations and coefficients are retained. The wheel calculation scratch array is zero-initialized so unassigned optional outputs cannot carry allocator/stack garbage.
- `FixedStepClock` schedules the unchanged **1/75 s** physics step. Tests at 30/60/120/144 display Hz produce the same tick-input trajectory. Catch-up is capped at eight ticks/frame, excess time is dropped under overload, and pause/focus loss/tab hiding clear accumulated time and input. This avoids a frozen tab causing a huge physics catch-up; it can slow game time on an overloaded machine rather than silently increasing physics dt.
- Native/core builds disable FP contraction to reduce avoidable cross-target differences. This is not a lockstep guarantee or a substitute for original Mac reference captures.

### Verification

- Native CTest **7/7 passed**; full native and Node/wasm stock integration suites also passed.
- Each of the three cars settles onto the road, accelerates/shifts, brakes and steers. Repeated fixed-seed runs match exactly within each build. Tests verify zero-load and representative positive-load tire outputs are finite, deterministic TT800 reset, and fixed-step catch-up limits.
- **45 native/wasm vehicle snapshots** across three 15-second settle/accelerate/brake sequences match the stated test tolerances. Observed maximum position difference: **0.000122 m**; velocity-component difference: **0.000021 m/s**. These are bounded straight-line regression tests, not proof of long-race or crash/replay determinism. Road/contact traces still pass (current FP-contraction settings yield zero observed difference for the existing 246 samples).
- Full native vehicle tests pass under Clang 19 ASan/UBSan with leak checking, including repeated car/reset lifecycles.
- Chromium/SwiftShader smoke test drives using real keyboard input through the start delay, confirms acceleration and wheel contacts, checks pause/resume, focus-loss pausing/input clearing, reset/car change, and returning to inspection. Prior parser/contact/GL/mobile/error checks also pass.

For native sanitizer builds with installed compiler runtimes:

```sh
cmake -S . -B build/sanitized -DCMAKE_CXX_COMPILER=clang++-19 \
  -DCMAKE_BUILD_TYPE=Debug -DREDLINE_SANITIZERS=ON
cmake --build build/sanitized --parallel
ctest --test-dir build/sanitized --output-on-failure
build/sanitized/vehicle_runtime_test build/web/assets/runtime.rlbin
```

### Still incomplete / next

This is the first playable driving slice, **not a complete race**. Next: instantiate map solid entities and test scenery collisions; bring up checkpoints/lap timing, restart/finish flow and race rules; then AI, replay/UI/audio and remaining presentation features. Vehicle coverage is currently limited to the three displayed four-wheel, non-flying stock cars in simulation mode. Weather variants, alternate modes/add-ons, complete laps, scene-prop impacts, arbitrary plugins and long browser soak tests need broader validation. The original outside-road fallback, recovery behavior and other legacy edge cases remain candidates for targeted tests. Alpha/depth rendering and the reported tire-sidewall artifact remain deferred as requested. SDK reference files remain outside Git.


## Milestone 05 — map entities, scenery collision and solo lap timing

Click **Start solo race**, then choose one or three laps. Original solid map objects now participate in collisions and movable props follow their simulated poses in the renderer. The HUD shows the next checkpoint, current/best lap and race time; crossing the final finish line freezes the session and R starts a fresh race. This is still a limited solo slice, not the original full game interface.

### Original code and lifecycle

- `gameinitexit.cpp::ProcessMapInfo()` now creates the map entities through the original `EntityNew()`: environment masks, `.mdl` versus `.ent` handling, definitions, positions/Euler transforms, protected-object flags, movable sleep state, checkpoint geometry and corner signs. The entire allocation graph is owned by the session and released on restart/unmount/failure.
- `gameframe.cpp::MotionFrame()`, `PhysicsFrame()` and `SolidPhysicsEntity()` now dispatch the original car/solid motion, activity/sleep tests, gravity, damping and path-following code. Simulation order is **motion → collision → lap check → user controls → physics → frame increment**, still at 75 Hz. Camera/render/network/effects parts of `GameFrame()` remain excluded.
- The original car/solid box collision and impulse routines now execute against instantiated scenery, including fixed-body response, movable mass/inertia, ground contact and `untouchable` disqualification. **Model-only scenery remains non-solid**, matching the original loader; visible buildings are not automatically new colliders.
- Stable original-map indexes connect generated scene draws to runtime entities, including filtered null slots. Renderer transforms follow the actual entity pose; vehicle/wheel transforms and the deferred tire alpha/depth issue are unchanged. Manifest version 2 requires regenerated map-index metadata rather than silently accepting an old visual-only bundle. Random per-entity texture/color selection is not yet reflected by the preview renderer.
- `LapCheck()`/`CheckPointPass()` provide the original ordered checkpoint progression, lap counters, lap frame stamps and finish frame. The wrapper supplies nonblocking start/pause/reset/frozen-results states. Race elapsed time excludes the five-second countdown; per-lap time starts when the car crosses the start line, so the first grid-to-line interval appears in total race time but not the individual lap time.
- `gameinitexit.cpp` and `gameframe.cpp` now supply their original globals. The temporary `road_world.cpp` was removed, not linked alongside duplicate definitions. Configuration/render globals remain small seams. Online record registration, ghost logging, SDK audio/FFB and effects remain explicitly disabled.

### Small correctness changes

- Loop checkpoint spacing now uses floating-point division instead of truncating the road span to an integer step (which made all 64 checkpoints coincide on a path with fewer than 64 spans). The legacy span and start/finish locations are retained; vehicle force/handling equations are untouched.
- Checkpoint timestamp writes reject negative/out-of-range lap indexes and invalid checkpoint/lap-count indexes. In particular, driving backwards through multiple loops can produce `lap < -1`, which the original `lap == -1` guard did not protect.
- Reset clears checkpoint entity references, lap/result flags, seed/entity IDs, and all session allocations. Invalid lap counts fail cleanly without a live/dangling entity list.

### Verification

- Native CTest **8/8 passed**, plus full stock parser, road, three-car physics and new scene/session integration runs.
- Stock City object visibility and initial transforms are checked against the parsed map. Real fixed and movable stock collision boxes are placed in the car's path, then exercised through the original **CollisionFrame entity-list dispatch**, not replacement collision geometry. Tests assert fixed impact response/rollback, movable motion, finite poses, protected-object disqualification and clean reset.
- Controlled road-position fixtures exercise ordered checkpoints, shortcut/wrong-way rejection, lap/finish frame stamps, one-lap result freezing and restart. These are **lap-rule unit/integration tests, not an automatically driven full physical lap**. Short analytic roads also verify fractional checkpoint spacing.
- Node/wasm runs the same suites. Fixed/movable impact traces and one-lap timing currently match native with **zero observed field difference** in the sampled fixtures. Existing 246 road samples and 45 three-car trajectory snapshots still pass; observed vehicle position difference remains **0.000122 m**. This does not establish crash/long-race lockstep or original Mac executable parity.
- Clang 19 ASan/UBSan with leak checking passes CTest and the full stock vehicle/scene-session runs.
- Chromium smoke exercises real-keyboard acceleration, checkpoint/clock progress, solid-object counts, one/three-lap selection/reset, three-car changes, pause/focus loss, GL errors and responsive layout, alongside previous inspector/error checks. Browser finish presentation is wired to the native-tested result state; a full human-driven browser lap and longer soak remain acceptance work.

Reproduce using `./scripts/build_web.sh`, `./scripts/test_runtime_wasm.sh` and `NODE_PATH=/usr/local/lib/node_modules node tests/browser_smoke.cjs`. Sanitizer integration command: `build/sanitized/scene_session_test build/web/assets/runtime.rlbin`.

### Next

Complete full-lap/longer-session acceptance, then bring up the original AI/opponent control path and car-to-car fixtures. Map/car/environment selection, weather/modes, persistence, original menus, audio, replay and full rendering fidelity remain unported. Do not treat the current solo finish panel as completion of the full M3/M4 roadmap gates.


## Milestone 06 — original AI opponent, car impacts and full-lap acceptance

The race panel now offers **Opponent → AI Mustang/Mini/Diablo** and **Driver → Watch original AI demo**. Solo practice remains the default. One optional opponent can use the same car model as the player; both render as separate instances with their own wheel/pose state. Position and opponent speed/lap/finish are shown. An opponent winning no longer freezes an unfinished player: the player can continue to finish, then reset.

### Engine and ownership

- `source/ai.cpp` is compiled unchanged: original waypoint steering, throttle/brake/slip control, gear/clutch handling, power/route cycles, collision prediction, overtaking and stuck recovery. The entity-input dispatch was extracted unchanged from `ControlFrame()` into `ControlEntities()`; menu/platform input remains excluded.
- **AI retains its original assisted `CarPhysicsEntitySimple()` path. Human-controlled cars retain `CarPhysicsEntitySimulation()`**. There is no global arcade-mode switch or new substitute vehicle model. AI power assistance and original recovery remain enabled, rather than silently making the AI behave like a human simulation car.
- The portable owner now creates one/two separately allocated car entities and deeply clones each mutable definition array. Grid stagger, lane, start direction and initial overtake/lap rules mirror `InitCars()`, including reverse point-to-point spawn selection. Parser/raw caches remain separate and unmodified by per-car add-ons. Deterministic AI cycles use the portable seeded generator, not a promise of original Mac random/replay identity.
- Race state uses actual per-car finish frames for winner/result order; the first finisher still sets original `gRaceFinished`, while the wrapper freezes the local session only when the viewed player finishes. AI demo watches the actual original-AI entity, not an on-rails animation.
- GPU meshes/textures are shared, but race draw records are instanced per actor and removed on restart/inspection. Same-model races are tested explicitly; no wheel transform or deferred alpha/depth workaround was introduced.

### Safety corrections exposed by multiple cars

- The original car/car separation loop could never terminate for identical centers or sub-ULP movement. Ordinary impacts retain the old exponential separation and impulses. Only stalled separation gets a representable horizontal seed offset; a 1,024-iteration ceiling fails explicitly instead of hanging the browser. Tests cover overlap, coincident centers and tiny offsets at world coordinate 1,000.
- Off-road AI waypoint queries could store segment `-1`, then read converted geometry at that negative index before a later clamp. Portable queries now retain a valid cached segment (or zero when invalid); overtaking lookahead likewise bounds its starting index. These are safety fallbacks for formerly undefined queries, not a rewritten navigation algorithm.
- Successful original `RoadCenterCar()` calls are counted for acceptance diagnostics, so test laps cannot silently pass by recovery teleporting around problems.

### Verification and measured scope

- Native CTest **9/9**, stock integration and Node/wasm suites pass. Clang 19 ASan/UBSan with leak checking passes the full AI, vehicle, scene/session and road integrations.
- Full original-AI laps complete for **all three cars**. Separately, each car completes a full lap through **full simulation physics** using test-side original-AI control generation, normalized steering/clutch, a 65% throttle ceiling and a 20 m/s test speed limiter. These conservative controller limits are **only in the test executable**, not runtime physics or browser driving. No positions/velocities are assigned to follow the road. Every gate transition must be ordered, poses remain finite/in track-height bounds, and no recovery calls occur.
- A **three-lap Mini full-simulation run (~362.6 seconds of race time)** has an exactly repeated finish frame after reset within each target. All laps have zero recovery calls and sub-2 m per-tick displacement, guarding against teleport/snap-through acceptance. This expands coverage beyond the previous controlled-position lap-rule fixtures; it does not replace human handling or original Mac comparisons.
- Two-car stock box impacts run through collision dispatch; tests check separation, velocity transfer and independent mutable car arrays. An actual two-AI same-model duel completes. Another test lets the AI finish while the player waits, verifies continued ticking, then uses controlled checkpoint positions to test the late player's finish/result ordering. Invalid-opponent startup frees the partially constructed session.
- Existing **45 solo snapshots remain exactly unchanged within the native build** across this refactor; native/wasm position difference remains **0.000122 m** for that original short-input suite. The 20 two-car AI snapshots show up to **0.189484 m** position and **0.099654 m/s** velocity-component difference across native/wasm. AI control thresholds can amplify tiny numeric differences; these are bounded regressions, **not lockstep guarantees**. Seven full-lap/soak fixtures finish on both targets with zero recoveries; observed maximum total-time difference is **0.17334 s** under the current conservative fixtures.
- Chromium smoke checks AI acceleration, demo/manual switching, same-model draw instances, opponent selection, pause/focus/reset and draw cleanup. A separate **real-time browser run completes an original-AI Mustang lap (79.280 s race time)** without recovery, verifies the finish HUD/frozen clock, then resets. This uses normal browser frame scheduling, not a fast-tick or teleport API.

Reproduce with the existing build/Node scripts, `tests/browser_smoke.cjs`, and extended `tests/browser_race.cjs` (Playwright, about 85 seconds). Native sanitizer integration: `build/sanitized/ai_runtime_test build/web/assets/runtime.rlbin`.

### Remaining

Browser race selection is still limited to City/daylight/simulation, three cars, one opponent and normal laps. Original menus/results, more opponents/tracks/weather/modes, persistence, audio, replay, rendering parity and original-Mac reference validation remain. The current slice now has automated City full-lap/longer-session acceptance; it is not the complete restored M4 experience. Tire cutout/transparency remains deferred unchanged.


## Milestone 07 — second track and demand-loaded graphics

Choose **Track → High Speed Loop** to inspect or race the second original circuit. Changing tracks during a race starts a fresh race with the existing car/opponent/driver/lap settings. A compact speed/lap/time/status overlay keeps racing information visible without scrolling through the inspection panels; on desktop the viewport stays visible while scrolling settings.

### Asset and world lifecycle

- Manifest version **3** catalogs both original maps, stable map-object indexes, shared meshes/textures and inspection centers. Native exports declare the supported map names; startup verifies the catalog order/names rather than silently pairing one map's graphics with another map's collision data.
- Only the selected track and the three cars fetch/upload their graphics at startup. Selecting the other track requests its missing resources, shares existing car/common GPU data, and installs its tagged draws once. Returning to a warm track does not refetch or duplicate its draws. The compact original-definition/road bootstrap is still resident as before; this is demand-loaded **graphics**, not a claim that every runtime payload is streamed.
- Track changes pause and clear input while loading. GPU resources and tagged draws are prepared before committing the physics world. The native backend opens/validates the target world before the old vehicle session is destroyed; failure restores its prior globals. Failed fetches abort outstanding requests and restore the old track/session for retry. An already-paused clock stays paused; previously running play resumes only on a visible/focused page. Successful changes clear actors/checkpoint references/timing and instantiate the new map through the existing original loader.
- The new track includes legitimate **empty null/flare models**. Empty mesh files are accepted only when their material-group list is also empty, recorded as no-draw cache entries, and never sent as invalid zero-vertex GPU uploads. Particle/flare effects themselves remain disabled.
- Both generated tracks total **101 model/variant entries** (including empty ones), **138 textures**, about **71.2 MiB** on disk. Measured City-first asset transfer is **42.4 MiB**, reaching **71.1 MiB** after visiting both tracks. These asset counters exclude the code/wasm/manifest overhead; failed/retried downloads can add traffic. GPU caches intentionally retain the two selected tracks for the page lifetime; eviction/unbounded catalogs are not implemented.
- Expanded static dependency roots resolve **340 assets with no missing explicit references**. Runtime-generated/optional names still require separate coverage. No force equations, 75 Hz timing, wheel transforms or alpha/depth behavior changed in this milestone.

### Verification

- Native CTest **9/9**, stock integrations and Node/wasm suites pass. Existing short solo/road/impact traces remain within their prior bounds. Nine full-lap/soak fixtures now include High Speed Loop's original-AI Mustang and full-simulation Mini; all require ordered checkpoints, finite bounded poses and zero recovery calls. Full-simulation tests retain the conservative **test-only** controls described in milestone 06.
- Six alternating City/High Speed race starts verify map identity, fresh lap/checkpoint state, two-car ownership and exact repeated City sample values on return. A fault injected into a parsed test definition forces target-road compilation to fail after world globals change, proving the old live vehicle/world are restored. The test restores the definition afterward; no source asset bytes change.
- Clang 19 ASan/UBSan with leak checking passes the expanded AI/track integration and CTest.
- `tests/browser_tracks.cjs` checks **all track-exclusive mesh/texture requests**, not just one sentinel file: unselected assets are absent at startup, fetched on first visit, and not fetched again after warm switches. It checks inspection/contact, real driving, changing tracks mid-race, stable draw counts, invalid native selection, direct High Speed startup, mobile overflow and the in-canvas HUD.
- A deliberately missing High Speed mesh preserves the old paused race/clock and leaves no partial target draws; removing the failure and selecting again succeeds with a new race. Existing parser/drive/AI/focus/GL/browser-error smoke tests also pass.
- A real-time Chromium **High Speed AI lap completes in 77.080 s** race time with zero recovery calls, then verifies finish/frozen clock/reset. Native/Node full-lap comparison remains a bounded regression, not lockstep: the existing nine fixtures show at most **0.17334 s** total-time difference in the current runs.

Reproduce with the build/wasm scripts and:

```sh
NODE_PATH=/usr/local/lib/node_modules node tests/browser_tracks.cjs
REDLINE_TRACK=1 NODE_PATH=/usr/local/lib/node_modules node tests/browser_race.cjs
```

### Next

Expand selection/coverage to further tracks and reverse/point-to-point/weather modes before claiming stock-game coverage. Persistence, original menus/results, replay, browser audio, multi-opponent grids, full renderer fidelity and original-Mac reference validation remain. Keep the deferred whole-renderer tire cutout/depth work unchanged until addressed globally.


## Milestone 08 — original reverse-direction racing

The race panel now includes **Direction → Normal / Reverse**. Both City and High Speed Loop work with manual driving, the optional opponent and the AI demo in either direction. Changing direction starts a new race; the direction persists across resets and track changes. The title/HUD mark reverse races. Deep links accept `?track=1&race=1&reverse=1` (and optionally `demo=1`).

### Engine behavior retained

- `PortableStartVehicle()` accepts an optional requested reverse flag, defaulting to false for existing callers. It supplies the flag **before** original `ProcessMapInfo()`, which composes it with the stock map's own reverse flag. Telemetry reports the requested direction relative to the map default, not an ambiguous raw-road flag. A parsed-definition test covers maps whose default direction is already reversed.
- Existing original code handles the mirrored grid/stagger, facing direction, reverse waypoint/speed queries, raw-road lap wraps, descending checkpoint positions and finishing. No replacement steering model, negative throttle trick, flipped gear ratios or modified checkpoint algorithm was added. **W remains forward gas in ordinary positive gears**, relative to the car's reversed heading; A/D remain car-relative steering.
- Both directions reuse the same procedural-road cache and GPU assets. The road compiler already stores forward/reverse speed data; changing direction needs no graphics download or rebuild. Wheel transforms, force equations and 75 Hz scheduling remain unchanged, including the deferred tire alpha/depth issue.
- A validated direction-aware browser start export extends rather than silently changes the old four-argument `rl_race_start`; old exports continue to start a stock/default-direction race. Invalid direction values fail before deleting the active session/draws.

### Verification

- Native CTest **9/9**, stock integrations and Node/wasm suites pass. Bundle-independent AI steering/collision-prediction units now run even in ordinary CTest. **14 full-lap/soak fixtures** now include original-AI Mustang and conservative full-simulation Mini reverse laps on each track, with ordered gates, finite bounded poses, zero recoveries and finish/frozen-result checks. A reversed three-lap Mini soak (~358.907 s race time) also has an exactly repeated finish frame after reset; the 14 current native/wasm lap/soak fixtures differ by at most **0.200012 s** in total time. Existing normal solo samples remain exactly unchanged within the native build; the prior cross-target regression bounds still pass.
- Direction fixtures verify reversed facing, mirrored non-overlapping two-car grids, wrapped descending checkpoint spacing, wrong-way/shortcut rejection, exact controlled lap-rule timestamps, reset to normal, and composition with a map's built-in direction flag. The controlled-position rules tests remain distinct from real physical laps.
- Failed target-world compilation while a reversed session is live restores the original map, car and effective direction. Tests restore their intentionally modified parsed definition fields; original raw assets are untouched. A same-model two-AI reverse duel also completes; regular AI recovery remains an original gameplay behavior, even though the single-car full-lap acceptance fixtures require none.
- Clang 19 ASan/UBSan with leak checking passes the full direction/AI, vehicle and scene-session integrations and CTest.
- `tests/browser_directions.cjs` exercises the reverse deep link/HUD, real keyboard acceleration through the countdown with forward gears and reversed world travel, invalid-direction preservation of a paused race, normal/reverse restarts, an AI opponent, direction retention on track change, no direction-only downloads, GL errors and mobile layout. Prior browser smoke and track/cache/failure-retry tests also pass.
- A real-time Chromium **reverse High Speed AI lap completes in 76.693 s** simulated race time with no recovery, then verifies finish/frozen clock/reset. Native/Node comparisons remain bounded regression checks, not lockstep or original-Mac reference parity.

Reproduce with the existing build/wasm scripts and:

```sh
NODE_PATH=/usr/local/lib/node_modules node tests/browser_directions.cjs
REDLINE_TRACK=1 REDLINE_REVERSE=1 NODE_PATH=/usr/local/lib/node_modules node tests/browser_race.cjs
```

### Remaining

Reverse acceptance currently covers the two **loop** tracks, not point-to-point challenges. More tracks, stop-at-finish rules, weather/modes, persistence, original menus/results, replay, browser audio, multi-opponent grids and renderer/reference parity remain. Do not extrapolate these loop tests into restored challenge/progression support.


## Milestone 09 — browser-local settings and personal-best laps

The **Local profile** panel shows the personal best for the selected setup and whether saves are persistent or session-only. Car, track, lap count, direction, opponent and human/demo choices survive reload. A reload normally opens the studio; only the explicit `race=1` URL auto-starts. Valid URL choices override saved fields, making shared/debug links predictable.

### Scope and integrity

- Browser-owned version-1 JSON under `redline.browser.profile.v1` is deliberately separate from read-only legacy `config.cfg`. It uses stable car/map filenames, not catalog indexes. Settings are validated against the current catalog; lap choices are limited to the supported one/three options.
- Personal-best keys include car, map, requested direction and the exact opponent setup. Data-package SHA and a versioned **sim75/automatic** ruleset prevent mixing incompatible builds. Records from a different data/ruleset context are ignored and pruned on the next save. They are **local informational records**, not signed/verified leaderboard results or restored original career/challenge progression.
- `PortableRecordLapFrames()` reads an integer delta from the original `lapTimes[]` frame stamps. It rejects incomplete/out-of-range laps, AI/non-user control, non-simulation modes and current disqualification. The HUD's rounded floating-point best time is not used as the stored result. JavaScript independently rejects AI/demo and disqualified telemetry and only processes each newly completed lap once.
- A clean completed lap can save before the race finishes. A later protected-object incident blocks later laps; it does not retroactively invalidate an already completed clean lap. Driver/setup changes restart the race, so AI laps cannot be inherited by switching to human control.
- Storage exceptions, quota failures and missing browser storage leave settings/bests usable in memory with a **Session only** notice. Invalid JSON, oversized saves and unknown schema versions are left untouched rather than silently overwritten; the user can explicitly clear them. Encoded size/record counts and frame values are bounded. Faster times already in storage are merged before writing, on a best-effort basis rather than a transactional multi-tab guarantee; storage events refresh the local record view without changing an active race's controls/world.
- **Clear Redline saves** asks for confirmation, pauses around the dialog, deletes only this app's key, and leaves the current race intact. Completed laps already seen at clear time are not immediately re-saved. New eligible laps/settings can create a new save afterward. Local storage is scoped to the browser/origin and can be evicted; no cloud sync/export or durable original config/IDBFS integration is claimed.

### Verification

- Native CTest is now **10/10** with Node available (the profile logic test is optional for native-only systems without Node), plus full native and Node/wasm stock suites. Read-only lap extraction is tested against exact original controlled-rule timestamps, including AI/DQ/non-simulation/incomplete rejection. All physical AI/test-controller lap fixtures are ineligible for human PBs.
- Standalone `tests/profile_test.cjs` covers normalized preferences/reload, exact-frame best selection, setup/data/ruleset separation, invalid values, AI/demo/DQ exclusion, unknown/corrupt/oversized saves, denied/quota storage, merging faster times and clearing only the app's key.
- `tests/browser_profile.cjs` checks actual UI selections/reload, URL precedence, profile display, improvement/slower-lap behavior, clear-without-replay, and denied/quota/corrupt storage while the app stays usable. Its positive capture/exclusion cases use **controlled read-only telemetry fixtures**, not a claim of driving a human lap. Actual native timestamp access/eligibility is tested separately; real AI full-lap browser acceptance also checks that no personal record is written.
- Existing native/wasm physics, road, scenery, reverse, cache/retry and browser smoke suites remain regression gates. Clang 19 ASan/UBSan covers the expanded native lap-accessor/scene and AI integrations. No force equations, 75 Hz timing, renderer transparency or wheel transforms changed.

Reproduce with the existing build/wasm scripts and:

```sh
node tests/profile_test.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_profile.cjs
```

### Remaining

This saves only the current browser race slice. Original menus/results, progression, arbitrary settings/add-ons, replay, audio, more tracks/modes/opponents, original config-file persistence and renderer/reference parity remain unported. Keep the deferred whole-renderer tire cutout/depth work unchanged.


## Milestone 10 — particles, racing instruments and browser audio

- Original `particles.cpp` definition/emission/movement/lifetime/clear routines now run after physics at **75 Hz**. A separate seeded xorshift cosmetic stream preserves gameplay/AI RNG. Allocation is bounded to 4,096 particles, 128/request and 30-second definitions; disabling effects and stopping/resetting the session clears them. Original smoke/fire/dust and collision sparks use five original sprites. A portable collision seam removes an extra timestep factor (callers already scale spark quantity).
- WebGL2 renders depth-tested, depth-write-disabled, back-to-front camera-facing billboards and velocity-aligned spark streaks. This is a new presentation backend, not a port of the whole legacy renderer. Weather/screen droplets, tire tracks and global material transparency remain deferred. Wheel transforms and tire alpha/depth behavior are unchanged.
- Canvas instruments read native RPM/max RPM, gear, speed, pedals and damage. A course-centerline minimap marks both actors and driver heading; lap, race clock, countdown, pause and finish remain visible. Rendering never writes physics state. Existing exact-frame personal-best eligibility/ruleset is unchanged.
- `audio.py` independently converts 46 original **asnd/mIMA** samples to PCM WAV. Checked big-endian headers, mono continuous IMA ADPCM (zero predictor/index, high nibble first) and bounded sizes/rates are covered by known nibble, clipping, WAV and malformed-input tests. It also supports checked 16-bit PCM AIFF conversion. Container interpretation is inferred from assets/statistical checks; it is **not validated against an executing SDK decoder**. No SDK code, headers or binaries are included.
- Web Audio is created/resumed only on an explicit gesture. Lazy sample decoding is cached. Original RPM/throttle engine curves, hall crossfade, surface-dependent skid and speed-dependent wind drive looping sources; original collision sound references/volumes become bounded one-shots. Camera-relative stereo/distance, smoothed gains/pitch and an output limiter are browser replacements. Levels are calibrated for Web Audio, not a claim of identical Sound Tool mixing; Doppler, drafting attenuation, horn/turbo/music and complete original audio behavior remain unported.
- **Enable sound / M**, mute and volume are explicit. Pause, focus loss, reset, track/car changes and leaving a race stop voices; epoch checks reject late asynchronous starts. Missing samples fail independently of driving. Audio remains off by default; presentation choices are currently session-only.

### Verification

Native and ASan/UBSan CTest **11/11**, stock vehicle/scene/AI integrations and native/Node wasm trace/full-lap suites pass. Tests assert identical vehicle snapshots and gameplay RNG with effects on/off, bounded allocation, deterministic visual reset, motion/lifetime/disable cleanup and the 64-event sound queue. Existing native/wasm trace tolerances are unchanged.

`tests/browser_effects.cjs` checks real gesture unlock, decoded original engine duration/energy, loop and crash-source creation, HUD visibility, particles and GL errors, effects toggle and pause/resume/mute/view cleanup. Existing smoke, track/cache/retry, direction and local-profile browser suites pass. A real-time Chromium reverse High Speed AI lap finishes in **76.693 s** simulated time with no recovery, frozen results and reset checks.

```sh
python3 tests/test_audio.py
./scripts/build_web.sh
./scripts/test_runtime_wasm.sh
NODE_PATH=/usr/local/lib/node_modules node tests/browser_effects.cjs
```

Generated manifest is now **v4**; rebuild assets and frontend together. The deployable bundle is ~80.2 MiB (101 meshes, 143 textures, 46 WAV samples); audio is lazy, not an extra startup preload. This is an initial presentation milestone, not complete renderer/audio parity or an original-Mac reference validation.


## Milestone 11 — global mesh transparency/depth correction

The previously deferred wheel artifact was reproduced in a close side view: the inside of the double-sided wheel material rendered over the nearer outside rim because the whole alpha group blended without depth writes. Correcting material fragment coverage and ordering fixes that view without changing wheel orientation, winding, suspension, steering or rotation.

### Renderer changes

1. Ordinary opaque faces and explicit alpha-test faces render with depth writes. Force-opaque source face flags continue to clear alpha use; no alpha intent is inferred from filenames.
2. Every alpha material gets a depth-writing **solid-core** pass: alpha >= 254.5/255. Transparent holes never write depth. The half-code-value tolerance only treats essentially full-opacity texels as solid; it is not a blanket 0.5 cutoff that would destroy glass and antialiased foliage.
3. Remaining nonzero, soft-alpha fragments blend with depth testing and **no depth writes**. The solid/fringe tests are complementary, so a fragment is not blended twice. Original explicit alpha-test uses `alpha > 0.5`, including when combined with alpha blending.
4. Mesh triangles are sorted globally by transformed centroid **view-space depth**, stable for ties, across materials, instances and actors. Sorting is recomputed for camera/actor motion. A streamed shared index buffer batches adjacent triangles from the same instance without copying or reuploading vertex data. Mesh uploads retain one centroid/triangle; original actor/wheel matrices are resolved once per visible draw and reused across passes.

Mesh/draw entry points reject incomplete triangles, nonfinite position centroids and nonfinite static transforms. Read-only render counters expose opaque/core draw counts, submitted alpha triangles, blend batches and visible instances. Asset manifest v4, original payloads, local-record ruleset and all simulation code are unchanged.

### Verification

- Native and Clang ASan/UBSan CTest **12/12**, plus native/wasm stock physics, road, scenery, AI and 14 full-lap/soak trace fixtures pass with the existing numeric tolerances.
- `tests/browser_rendering.cjs` reads **real WebGL framebuffer pixels** for near/far opaque alpha texels in a single double-sided group, zero-alpha holes, soft glass ordering within one mesh and across translated instances, explicit alpha-test and force-opaque faces. Reversing the camera reverses glass ordering. All three stock cars are orbited from both sides with no GL errors.
- The same GPU fixtures fail against milestone 10 as a negative control: a farther opaque surface incorrectly wins, and glass layers follow submission order. Before/after wheel screenshots also show the outer rim now winning over the inside; they are development proof, not an original-Mac reference comparison.
- Existing browser smoke, effects/audio, track/cache/failure-retry, direction and local-profile suites pass. A real-time reverse High Speed AI lap still completes in **76.693 s** simulated time with no recovery and finish/frozen-clock/reset checks.

```sh
NODE_PATH=/usr/local/lib/node_modules node tests/browser_rendering.cjs
```

### Remaining and next

Triangle-centroid sorting is not order-independent transparency: intersecting/cyclic transparent surfaces can still require splitting or a more advanced technique. Particles retain their separate sorted pass rather than a unified mesh/particle transparency queue. Full physical-GPU/cross-browser performance and original-Mac visual parity remain unverified. Next: lighting/shadows and persistent tire skid marks, then wider stock-track/multi-opponent coverage and horn/turbo/Doppler audio. The old blanket deferral of tire alpha/depth work is now resolved for this milestone; no wheel flipping was introduced.


## Milestone 12 — directional lighting, contact shadows and tire skid marks

### Working

- The browser shader now uses the original environment's light direction (with map override) and ambient/diffuse colors. World diffuse is calibrated at **0.25 ×** the source value for this simplified texture shader; this is not complete fixed-function/material lighting parity. A neutral studio light remains available. Lambert diffuse is one-sided rather than `abs(dot(...))`, with back-face normal reversal only for explicitly two-sided materials. **Environment lighting** toggles the new path against the previous diagnostic shading.
- Both active cars receive soft, approximate **contact shadows**. A subdivided footprint follows original road-contact heights, uses original shadow color/intensity and sun direction, and fades with airborne height. Queries use local copies of the road index, never actor cache fields. These are a new browser approximation, **not restored stencil shadow volumes**, scenery shadows or arbitrary mesh/bridge shadow receivers.
- Original `tracks.cpp` strip generation is compiled without its old GL draw backend. The existing full-simulation `CarCreateEffects()` decides when wheels emit marks, every fifth physics tick, using original surface slip thresholds/textures, width, intensity, UV continuity and 0.02 m ground lift. No synthetic slipping, handling changes or RNG draws were added. The original assisted AI physics does not run that full wheel-effect emitter; this milestone does not invent opponent tire-slip telemetry.
- Marks persist across render frames/pause until the original **512-segment** buffer evicts 256 old segments, or until reset/stop/toggle clears them. Portable attachment handles are one-based, bounds checked, texture checked and invalidated on clear, fixing the original zero-sentinel/stale/first-segment ambiguity. Nonfinite/degenerate geometry is rejected. Handle allocation stops safely if integer ID space is exhausted, rather than wrapping into stale handles.
- Three original track textures join the five particle textures in the additive manifest-v4 effects catalog (**146 textures**, 101 meshes, 46 WAVs; bundle still ~80.2 MiB). **Rebuild frontend and assets together.** The new depth-tested/depth-write-disabled ground pass renders after mesh solid coverage and before soft glass/particles, batches matching track textures and fades distant marks to limit aliasing. Shadow and mark state do not leak into later mesh/particle passes.
- Presentation switches are session-only. Disabling **Tire skid marks** clears its buffer; pause preserves it. Existing wheel transforms, 75 Hz scheduler, force equations, full-human/assisted-AI distinction and personal-best ruleset remain unchanged.

### Verification

- Native and Clang ASan/UBSan CTest **13/13** pass, plus full stock vehicle/scene/AI integrations. New track tests cover width/lift/intensity/continuity, repeated bounded eviction, changed texture, stale/future/negative/extreme handles, clear/toggle and nonfinite/degenerate inputs.
- Vehicle fixtures compare exact snapshots and gameplay RNG with particles/marks on versus off while the other run performs extra shadow-style road queries. They also verify actor road indices stay unchanged. Native/Node wasm trace and 14 full-lap/soak suites retain existing tolerances; the new track tests run under Node/wasm too.
- Real WebGL pixel tests distinguish upward/downward normals with directional lighting; the old `abs(dot)` path produces matching brightness for the same pair. Existing cutout, solid-alpha, soft-glass, transformed sorting and wheel-side tests still pass.
- `tests/browser_ground_effects.cjs` uses real keyboard launch slip to create marks and proves **actual framebuffer pixels change** when in-view marks/shadows are disabled. It checks persistence under pause, bounded counts, reset/stop/toggle cleanup, two-car shadow submission, GL errors and mobile layout. It deliberately reframes the camera to keep the launch-slip marks in view instead of treating off-screen marks as a renderer failure.
- Existing smoke, effects/audio, track/cache/retry, direction and local-profile browser suites pass. A real-time reverse High Speed AI lap still completes in **76.693 s** simulated time with no recovery and finish/frozen-clock/reset checks.

```sh
NODE_PATH=/usr/local/lib/node_modules node tests/browser_rendering.cjs
NODE_PATH=/usr/local/lib/node_modules node tests/browser_ground_effects.cjs
```

### Remaining

No claim of original-Mac visual parity or physical-GPU/cross-browser performance. Per-material lighting colors/specular/environment reflections, original stencil/scenery shadows, night/headlights, advanced intersecting/particle transparency and mark distance-mipmap parity remain incomplete. Next expand stock-track coverage, then multi-opponent grids and horn/turbo/Doppler audio in separately tested milestones.


## Milestone 13 — original in-game UI, not a redesigned replacement

### Original source now running

- `rendercar.cpp::RenderGauge/CarRenderPanels` run the original gauge-fit calculation, face/pointer images, redline geometry, needle math, positions, units and gear text. Stock/default units remain **MPH** (not the former prototype's digital km/h dial).
- `text.cpp` runs original font metrics, glyph layout, inline icons/color formatting, message buffering and fades with `test.font` and the original full-resolution atlas. The former no-op fading-message hook is removed. Portable text formatting is bounded to the existing 512-byte message slots; a format-string hazard is also corrected without changing valid text output.
- `infodisplay.cpp::GameShowInfo` runs original race/countdown, authored map overview/markers, corner/wrong-way/tow signs, pause, results, dimming and escape displays. The original background-fade function and ordinal helper are compiled from `interfaceutil.cpp`. The original `HandleEscModeInput` selection logic is compiled from `controls.cpp`, not replaced with a new DOM menu.
- A **narrow 2D GL capture adapter** handles the immediate primitives, matrix/attribute stacks, colors, UVs, sampler settings, original perspective coordinates and supported blend operations. A small WebGL backend plays those captured triangles. This is not a game-wide fixed-function GL emulator. Original 3D car rendering and blocking menu loops remain excluded by explicit guards, while these original UI routines run.
- Browser adapters provide monotonic display time, actual texture dimensions, pause key labels and escape input delivery. Original escape selection handles Cancel/Retry/Exit; Exit temporarily returns to the diagnostic launcher because the original main menu is not running. Offline network/chat and OS iTunes services remain unavailable, not fabricated as working features.

### Assets and presentation

- Full-resolution UI images, all seven gauge definitions/variants, the font and authored overviews are preloaded/bound by original file reference. Manifest is **v5**: rebuild frontend and assets together. Deployable bundle is ~**92.1 MiB**, with 101 meshes, 171 textures and 46 audio samples; raw package payloads are unchanged.
- A bounded, timed **offline ImageMagick PICT conversion** replaces placeholders for original legacy images, including `whitediamond.pct`. UI conversion failures stop the build instead of silently substituting white artwork. Decoded channels are preserved; no invented color key or replacement art is used. This requires ImageMagick in addition to Pillow and does not use or ship a Mac SDK. QuickTime-versus-ImageMagick pixel parity is not established.
- The redesigned `browser/hud.js`, HUD canvas and DOM race overlay are removed, along with in-race prototype title/caption overlays. Racing uses the original default 4:3 proportions rather than rearranging original instruments for narrow layouts. External HTML controls remain explicitly diagnostic until the original main/selection/options menus replace their normal role.
- Existing renderer/audio approximations from earlier milestones are unchanged and remain provisional. This milestone does **not** claim complete original-game or original-Mac visual parity.

### Verification

Native/ASan/UBSan CTest **14/14**, plus stock UI, vehicle, scenery and AI integrations pass. Native/Node UI fixtures check matrix/strip conversion, original stock gauge choice, glyphs/icons, countdown/race/pause/results text, escape cancellation and no position/velocity/RPM/RNG mutation from rendering. Full native/wasm physics traces and 14 lap/soak fixtures keep the same tolerances.

`tests/browser_original_ui.cjs` checks original texture/font selection across all three cars, no placeholder diamond or missing UI bindings, no redesigned HUD, original pause text, original escape Cancel/Retry/Exit handling, 4:3 mobile layout and zero GL errors. Existing smoke, effects/audio, ground-effects, alpha/depth/lighting, tracks/cache/retry, directions and local-profile browser suites pass. Tests that previously inspected the redesigned DOM HUD now inspect the native UI/diagnostic telemetry instead.

A real-time reverse High Speed AI lap completes in **76.693 s** simulated time with no recovery, displays the original **1st Place / Best Laps / Best Drivers** result presentation, keeps the result clock frozen and resets cleanly. Native controlled display fixtures are separate from that real physical lap; screenshots are development evidence, not original-Mac reference comparisons.

```sh
NODE_PATH=/usr/local/lib/node_modules node tests/browser_original_ui.cjs
build/native/ui_runtime_test build/web/assets/runtime.rlbin
./scripts/test_runtime_wasm.sh
```

### Next fidelity milestone

Restore the original main menu, car/map selection and options through browser-safe event scheduling using this font/drawing path. The diagnostic launcher is not a substitute for those menus. Replay/network UI, complete original configuration/progression and renderer/audio reference validation remain unfinished.


## Milestone 14 — original main, selection and options menus

The default entry now runs `InterfaceMainLoop` and the original Quick Race flow, not the external diagnostic launcher. Original `interface.cpp`, `interfaceoptions.cpp`, `mapselection.cpp`, `carselection.cpp` and broader `interfaceutil.cpp` drawing/input logic run through the UI capture backend. Original authored wording, layouts, fades, descriptions and challenge locks remain; no replacement menu state machine or proprietary SDK code was introduced.

### Platform bridge and supported scope

- `platform/menu_runtime.*` adapts clock, browser input/focus, yielding, capability filtering, asset requests and the original `RunGame` handoff. Emscripten Asyncify suspends blocking loops with a 16 ms sleep. The yield callback renders menu/race frames because an Asyncify sleep also suspends the Emscripten main loop. Published menu frames remain visible between draws.
- Quick Race supports City Short Circuit / High Speed Loop, normal/reverse, original lap choices, Simulation, Daylight, three loaded car models/paint variants and at most one opponent. Original player-car challenge locks are preserved (initially Mini); the diagnostic harness can exercise all three models, but the original menu does not bypass locks.
- Unsupported modes, Time Trial/multiplayer/challenges/about, extra opponents, weather and unavailable options are disabled with an explicit browser-port description; activation is rejected as well as dimmed. No fabricated online/progression success. Replay backgrounds remain off.
- Supported original Gameplay options: units, HUD transparency and guide signs. Audio: sound volume and interface sounds. Original interface sound events reach the browser audio backend. Control/video/analog/rebinding/taunt/OS-music features remain unavailable.
- Five menu preferences use separate `redline.browser.menu-options.v1` storage, bound to the source hash, with bounds/type/size checks. Denied/corrupt/unknown data does not block menus or get overwritten. Existing diagnostic race/PB storage remains separate; AI/demo/disqualified runs remain ineligible. This is not original progression or a verified leaderboard.
- Original menu requests queue track/paint loading, await explicit acknowledgement, then start the portable race. Escape Exit returns to the original main menu; Quit freezes the final frame and asks for reload. Menu allocations are tracked for failure cleanup. Portable fixes initialize scrolling and replace a negative `char` color sentinel with an `int` for unsigned-char targets.
- Car previews retain original placement/rotation and authored wheel pose, using the existing provisional WebGL model backend, not a full restored original car renderer. Racing wheel transforms and physics are unchanged.
- Manifest **v6** must be rebuilt with the frontend: **123 meshes / 190 textures / ~112.9 MiB**. Original paint variants load on demand and are cached; required UI sprites do not use placeholder art.
- **F2 / Browser tools** exposes diagnostics; `?diagnostics=1` retains the studio/test harness and `?race=1` direct racing. Neither is the target main menu.

### Verification and remaining gaps

Native and ASan/UBSan CTest **15/15**, stock menu/UI/vehicle/scenery/AI integrations, Node wasm menu/UI integrations and all native/wasm trace/lap comparisons pass. Scheduler tests traverse original options/map/mode/car/opponents, race return and quit, including rejected race handoff cleanup. Native/wasm physics tolerances remain unchanged: solo position ≤0.000122 m; AI snapshot components ≤0.189484; 14 full-lap/soak fixtures ≤0.200012 s total-time difference.

`tests/browser_menus.cjs` covers default entry, disabled entries and locks, persisted Gameplay/Audio settings, map/direction/laps, car/paint/opponent selection, human acceleration, original menu return and mobile/GL checks. `browser_menu_failures.cjs` covers denied/unknown/corrupt preference storage and a failed paint fetch without an uncaught page exception. Existing smoke, UI, effects, tracks, directions, profile, rendering and ground-effects browser suites pass with diagnostic entry explicit. A real-time reverse High Speed Loop AI lap on the Asyncify build finishes without recovery in **76.693 s** simulated, with original results/frozen clock/restart verified.

Still unfinished: full original configuration/progression, replay backgrounds, network/replay/about/unsupported modes, broader content and exact renderer/audio/reference parity. The 3D preview, lighting/contact shadows and calibrated audio remain provisional. Embedded-window audio is a separate known issue; standalone browser audio works. No original-Mac pixel/audio parity is claimed.


## Milestone 15 — original redplug loading, third-party content and profiling

Default startup now mounts the original base archive through `platform/redplug.*`; the original file API decodes entries lazily using the independently written LZRW3-A decoder. Browser-local File/IndexedDB import mounts deterministic plug-in overlays before parsing, with original intended replaceFlag/car-map protection and case-insensitive names. Numeric references cannot be remounted under active menus/caches. Compatible added cars/maps enter the original selection flows. Existing 75 Hz human/AI physics and race wheel transforms are unchanged.

The browser renderer bridge reads original `.mdl` geometry and cached `.txr` mip records. S3TC uploads retain stored resolution/levels; checked DXT1/3/5 CPU fallback decodes every original level without regeneration. RGB `.raw`, independently inferred mIMA/PCM AIFF and browser RIFF/WAV audio cover additional supported inputs. A few unchanged uncached stock images still use generated fallbacks; unsupported new plug-in image types fail explicitly. Third-party compatibility is limited to the supported four-wheel/loop-track/Simulation/Daylight slice, not all historical plug-ins. No supplied real third-party package has yet been validated; the test plug-in is synthetic. Detailed constraints and resource budgets are in [REDPLUG.md](REDPLUG.md).

Plug-in bytes/order determine hash-qualified local save keys. Stock PB/profile/options are preserved byte-for-byte during modded play. Data-driven UI strings now pass as `%s` arguments instead of printf formats; a fixture with literal `%n`/`%s` car/map names exercises those safety seams without altering intended presentation.

Loading profiles expose HTTP/File/IndexedDB reads, native archive decompression, validation/mount, Wasm copies, model/metadata preparation, road compilation, texture decode/upload, mesh upload and first menu publication. Downloadable local JSON includes cache/resource timings, submitted bytes, native counters and heap capacity. Normal GPU timings are command submission; opt-in `profileGPU=1` synchronizes uploads and intentionally changes timing. Reports distinguish cumulative demand-load work from initial loader-ready wall time. The full ~204 MiB archive is currently fetched/copied before lazy entry decoding: streaming, fewer copies and deferred catalog/track preparation remain optimization work, not claimed solved.

Verification: native/ASan/UBSan CTest **18/18**; stock original-package menu/UI/vehicle/scenery/AI integrations; complete 1,623-entry decode and 1,002 cached-texture/mip validation/CPU decoding; Node wasm package/texture/bridge fixtures and prior native/wasm traces/lap tolerances. Chromium tests cover direct base loading, a separately mounted car/model/DXT-mip/track/audio plug-in selected through the original menus, actual human acceleration, protected stock car definitions, save isolation, compressed and forced-RGBA paths, profile download, bad-texture failure/recovery and plug-in removal. All prior browser suites pass (generated transport/error controls explicitly use `packages=0`). A real-time reverse High Speed Loop lap still finishes in **76.693 s** simulated without recovery, with original results/frozen clock/restart verified.

Remaining: real third-party compatibility samples, unsupported image/model/codecs and modes, package streaming/cache/memory optimizations, exact renderer/audio/reference parity, replay/progression/network services. Do not equate original package access with complete game restoration.


### Milestone 15 follow-up — fix black mixed-format mips and repeated archive transfer

A real Safari report exposed two regressions missed by the initial checks. Mixed legacy mip formats sampled black despite `GL_NO_ERROR`; whole-chain RGBA fallback now preserves those original levels consistently, with S3TC retained for uniform compressed chains. A new stock-pixel regression reproduces the failure on Chromium and verifies both base/tail pixels after the fix, rather than only testing synthetic textures and error codes.

The 347.434 s load was dominated by a 337.551 s HTTP body read, not 120 ms archive decoding. See [the report breakdown](REDPLUG.md#black-texture-and-slow-load-regression-follow-up). Added hash-keyed local base-archive caching, a SHA-verified local-file import path, explicit HTTP progress and archive-origin profiling. Browser tests block archive HTTP entirely and verify cache reuse/local-file recovery, rejected wrong-base files, cache clearing and storage-denied fallback. First-time HTTP loading remains a full archive read; proxy/tunnel throughput is not diagnosed beyond the supplied timing evidence.


## Milestone 16 — complete package catalog, demand-loaded graphics and environments

The package directory now supplies all 19 stock cars, 19 maps and four `.env` choices, with original Snow/showroom `.senv` roles. Original challenge locks, secret cars and hidden challenge maps are preserved; the original Quick Race menu shows six normal courses, while diagnostics expose the full catalog. Native original six-wheel/magic physics and point-to-point single-stage/stop-to-finish rules are connected without rewriting force equations or 75 Hz timing.

Weather selections reach native environment/surface loading and alternate Snow resolution, visual and physical object filters agree, and authored sky/map-fog data reach the provisional GPU backend. Initial add-on graphics are included, and graphics/paint/sky assets load on demand rather than loading every catalog entry at startup. Decoded raw bytes are released after graphics preparation; paint variants share GPU geometry. Weather-scoped PB keys preserve old daylight records, and generated-control saves are separate. A delayed-ack test also fixes duplicate host race handoff requests.

Manifest v7 must be rebuilt with the frontend; additional checked full-resolution base PICT/TIFF fallback pixels support previously omitted stock interiors/materials. No fallback is substituted for changed plug-in assets. All 19 cars and all 19×4×2 map/weather/direction start/drive combinations pass native/wasm and sanitizer checks. Original AI physically completes all six normal courses and Quarter Mile in both directions; the stop-to-finish gate has a controlled rule fixture. New-course cross-target timings are not lockstep (Snow differs ~0.72 s), and short start tests do not imply full race acceptance for every combination. Browser content/mip/sky/weather/geometry and existing regressions pass.

Still unfinished: full rain/snow precipitation, lightning, stencil headlights, environmental ambient audio, reflections/3D texture blur, broader game modes and original challenge/progression services. This expands accessible original content, not a claim that all renderer/weather/challenge behavior is complete. See [CONTENT_CATALOG.md](CONTENT_CATALOG.md).


## Milestone 17 — original precipitation and lighting

The original rain/snow emission and camera-drop simulation now run with bounded lists and an isolated camera snapshot/RNG. Authored lightning timing, sky flash and ambient/diffuse changes are connected. GPU stencil cones use original light definitions, geometry, masks and layered destination-color blending; dot glows, solid scenery timed lights and wet-surface light streaks are restored. L feeds the original light-button handler. A checked planar-alpha PICT importer fixes stock snowflakes that ImageMagick otherwise decodes as white squares.

Native/sanitized CTest is 22/22, with full stock weather/content integrations and wasm trace comparisons; browser weather/content/original UI and existing regressions pass. Real-time reverse High Speed remains 76.693 simulated seconds. This is not full reference-renderer parity: camera/frustum-edge stencil clipping and quality calibration still need Mac reference validation, and environmental audio/full reflection passes remain separate. See [WEATHER_LIGHTS.md](WEATHER_LIGHTS.md).


## Milestone 18 — original missing main-menu flows

Time Trial, Challenges and About are now enabled through their original C++ flows. Unlimited lap bookkeeping/run-up and local PB handoff, authored challenge thresholds/requirements/results/unlocks, dataset-qualified local challenge saves, and original scrolling credits are connected. Simulation remains the supported driving mode. Multiplayer, replay demonstrations and Time Trial ghost playback remain unavailable, not silently replaced. See [MENU_MODES.md](MENU_MODES.md) for precise behavior, tests and remaining limitations.


## Milestone 19 — recorded demonstrations and personal ghosts

Original stock challenge logs now decode and play through replay-aware physics, with looping, original Replay HUD, pause and direct Escape return. Human Time Trial best laps produce non-colliding additive ghosts and locally saved recordings; leaving Time Trial can play the available best recording. Native and JS both exclude playback from PB/medal credit. Bounded packet parsing/capture and transactional IndexedDB storage replace unsafe legacy copying, without networking/SDK dependencies or changes to live force equations/wheel transforms. All 12 stock recordings run through complete native/wasm loops; focused browser and isolation tests pass. Automatic replay camera choreography and background replay integration remain unfinished. See [REPLAYS.md](REPLAYS.md).


## Milestone 20 — original driving controls and cameras

Original full throttle/kickdown, manual transmission/clutch and neutral/reverse shifting, horn/indicators, camera/look-back/replay-view controls are connected. Standard gamepads provide independent pedals and original menu navigation; original Controls rebinding and Gameplay transmission/default-camera preferences now persist locally. Camera calculation uses isolated state/RNG and a local road index; a portable-only matrix-copy bounds fix avoids the original cockpit overwrite. Browser/OS media and network services remain excluded; arbitrary wheel calibration/FFB and automatic replay-camera choreography remain unported. See [INPUTS.md](INPUTS.md).

Sanitized CTest 26/26, stock native/wasm input integration, unchanged bounded physics traces, and focused browser input/menu/UI/replay/ghost checks pass. Browser checks cover actual manual launch, quick/held shifts, remap/reload, simultaneous controller pedals, disconnect/blur, escape-dialog controller navigation and touch full throttle after remapping.


## Milestone 21 — original driver model and animated arms

Original `driver.mdl` and its textures now render at each car's authored seat, with original steering/handbrake/shifter arm poses and steering-wheel graphic. Shared original pose math feeds the legacy renderer and browser triangle adapter. No-driver/arms-only, cockpit, menu-preview and ghost restrictions remain intact. Geometry is visual-only and exactly preserves physics/entity state and gameplay RNG in native/wasm tests. Sanitized CTest is 27/27; focused actual-pixel driver, menu, render, input and ghost tests pass. See [DRIVER.md](DRIVER.md).


## Milestone 22 — original multi-opponent grids

The original normal five-AI and optional eleven-AI opponent menus are enabled, including per-opponent car/paint choices and the persisted Allow big races option. Runtime, graphics/driver arms, lights, shadows, audio and results now handle all twelve slots. Ghost identity is separate from live AI slots. Multi-car races keep simulating remaining AI after the player finishes; solo stopped behavior remains intact. Full ordered-grid PB scoping preserves old solo/one-AI records. No vehicle force equations or AI algorithms were replaced.

Sanitized CTest 28/28 and focused browser grid/menu/input/UI/ghost checks pass. Native/wasm mixed grids cover both directions and all twelve cars completing a real High Speed lap (final finisher at 6,555/7,283 ticks). See [AI_GRID.md](AI_GRID.md) for precise limits, timing scope and device-performance caveats.


## Milestone 23 — original Arcade, Turbo Arcade and Strict modes

The other original gameplay choices are enabled for Quick Race and Time Trial. Selected mode reaches the original config/game state before physics starts, without changes to force equations or mode algorithms. Mode-qualified local PBs preserve legacy Simulation keys; original ghost headers, import setup checks and playback/loop initialization retain the recorded mode. Original challenge setup remains authoritative. Last mode selection persists with backwards-compatible menu preferences.

Sanitized CTest 29/29, stock native/wasm four-mode human/multi-AI and six-wheel/magic motion, mode-qualified ghost/recording checks, profile scoping and focused original browser flows/legacy regressions pass. See [GAMEPLAY_MODES.md](GAMEPLAY_MODES.md).


## Milestone 24 — recorded races behind original menus

Original menu backgrounds now play the just-recorded race, including its AI grid, moving solids, setup and gameplay mode; Time Trial retains its best-recording flow. The original Video background-replay toggle is enabled and persisted, with unsupported display options still disabled. Original replay camera selection probabilities/durations and camera transforms drive automatic background shots. Capture is bounded and replay-only, not replacement AI or a new persistent replay library. Menu config/info/frame/RNG and UI are isolated from background stepping; focus/toggle/new-world lifecycle and fallback are checked.

Sanitized CTest 30/30, native/wasm controlled multi-car recorded-motion/RNG checks and focused browser background/menu/ghost/mode/UI regressions pass. See [MENU_REPLAYS.md](MENU_REPLAYS.md).


## Milestone 25 — restore authored AI paints and original color selection

Removed the adapter's all-Mini/color-0 opponent override and repaired the legacy `opponentColors` parser type (file reference → integer, matching authored config/writeout). Original default opponents/paints now reach the race; original next/previous-car random palette selection is unchanged, with explicit selections retained rather than rerolled each start. Missing catalog cars retain safe original available-car fallback. Native/wasm authored-palette/RNG checks, browser GTI/color-2 upload assertions and the full twelve-car menu/grid pass; sanitized CTest is 31/31. See [AI_GRID.md](AI_GRID.md#opponent-paintdefaults-correction-milestone-25).


## Milestone 26 — window-wide Redplug drag-and-drop

Files can be dropped on the original game view, browser tools or loading/error view to add plug-ins locally and reload into the original menus. An active race pauses for explicit reload confirmation. Atomic IndexedDB append/update keeps other installed packages and order intact, including concurrent imports; malformed batches/storage failures do not replace the installed list. Directory preflight rejects malformed/unsafe entries before persistence, while native mounting and codec limits remain authoritative. Original file-picker replacement/removal and base-archive recovery remain available. Native physics/rendering code is unchanged.

CTest 32/32, pure import validation, actual browser file-drop/native catalog/reload checks, race cancel/confirm, append/concurrent update/error/storage-denial checks, and existing full file-picker package regressions pass. See [REDPLUG.md](REDPLUG.md).


## Milestone 27 — direct PNG textures for plug-ins

Added a bounded browser PNG decoder and lazy original-dimension RGBA upload, preserving unassociated alpha/hidden RGB without Canvas conversion. Common non-interlaced 8-bit color formats, all row filters and transparency are checked. The supplied Peugeot package's eight PNGs match independent Pillow RGBA exactly; both cars, alternate paint, NPOT textures and human driving pass browser verification. Two genuinely absent dirt-wheel textures use the original missing-reference `null.raw` behavior with warnings. Corrupt present textures remain errors. CTest is 33/33 and existing full package regressions pass; source assets are not redistributed. See [PNG_TEXTURES.md](PNG_TEXTURES.md).
