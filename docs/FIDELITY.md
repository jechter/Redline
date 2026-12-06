# Fidelity-first direction

The author's direction is to restore the original Redline as faithfully as possible,
not redesign or improve it. This supersedes prototype feature-expansion priorities.

## Porting rules

- Reuse original game/UI code, assets, fonts, layout, wording, behavior and defaults.
  Prefer browser/platform adapters over replacement game implementations.
- Browser changes should address actual platform constraints (WebGL, event-loop
  scheduling, input, audio unlock, storage), not introduce aesthetic or handling changes.
- Keep original 75 Hz simulation and the original full-human/assisted-AI distinction.
  Audit existing deviations rather than silently treating them as original behavior.
- Keep SDKs reference-only and outside Git; do not copy or ship proprietary SDK code.
- The web sidebar remains diagnostic scaffolding, **not** the target main menu.
  The custom canvas/DOM race HUD was removed in milestone 13 and replaced with
  original C++ UI drawing. Retain diagnostics separately as the original menus return.
- Remaining approximate lighting and calibrated audio are provisional, not reference
  visuals/sound. The contact-shadow substitute was removed in milestone 29;
  [original stencil shadow geometry and spark behavior](SHADOWS_SPARKS.md) now replace it.
- Separate necessary portability/safety fixes from behavior changes. Review previous
  cosmetic changes, calibrated
  mixing/lighting and projection approximations against original source/reference
  evidence. Do not silently revert memory-safety fixes or claim exact parity.

## Original UI code already present

| Area | Original source | Porting work |
| --- | --- | --- |
| Gauges/panels | `rendercar.cpp`: `RenderGauge`, `CarRenderPanels` | Run original drawing and gauge definitions through a narrow WebGL UI backend. |
| Race HUD, overview, pause/end/escape displays | `infodisplay.cpp`: `GameShowInfo`, `RaceInfoDisplay`, `RenderOverview`, related routines | Restore original state dependencies and drawing, not recreate the layout in DOM/canvas. |
| Font/text/message rendering | `text.cpp`, `text.h`, original `.font` and image assets | Preserve font metrics, inline formatting, glyphs, alignment, colors and fades. |
| Menus and transitions | `interface.cpp`, `interfaceutil.cpp`, car/map selection and option sources | Adapt OS input and blocking waits to browser scheduling while preserving menu decisions, flow and layout. |

The runtime bootstrap already includes `.font` definitions and the full asset-name
index. Full-resolution UI images/glyph textures are included in the GPU assets.
Milestone 13 compiles original text, race displays, gauges/panels, background fade
and escape selection code with explicit portability guards. The adapter captures
legacy 2D GL commands for WebGL and bridges browser time/input/texture metadata.
Milestone 14 also compiles original main/options/map/car/opponent menus. Their blocking loops yield with Emscripten Asyncify; browser adapters supply input, asset loading and race handoff. Unsupported services/choices are disabled explicitly, not simulated.

## Next implementation order

1. **Done, milestone 13:** original font/text drawing, gauges/race HUD, pause/results/escape displays and original escape selection handler, with native/wasm/browser tests. Redesigned race HUD removed.
2. **Done for the supported slice, milestone 14:** original main menu, Quick Race map/mode/car/paint/opponent selection and supported Gameplay/Audio options, using browser-safe waits and original challenge locks.
3. Audit provisional renderer/audio behavior and defaults against original source,
   screenshots and, if available, the original executable. Resume content expansion
   only when it supports that restoration path.

The original in-game UI and supported main/selection/options menus are now running.
Replay backgrounds, unsupported options/modes and original progression remain unported. Source-code reuse is not proof of pixel-identical original-Mac
rendering: visual/reference comparison and adapter limitations still need review.


## Original package path (milestone 15)

Default startup now mounts original redplug data and compatible user-selected plug-ins through a checked native directory/lazy decoder. Original cached mip chains and DXT uploads are preserved, with a CPU RGBA fallback per stored level. Generated meshes/RGBA are no longer the sole content path; unchanged uncached base images still have a converted fallback. The runtime renderer metadata bridge is not a replacement for authoritative original gameplay parsers. See [REDPLUG.md](REDPLUG.md) for supported formats, resource limits, save isolation and actual loading measurements. Broader renderer/audio/reference fidelity remains unfinished.


## Full catalog (milestone 16)

The mounted directory, rather than a fixed three-car/two-track list, supplies the stock catalog. Original challenge/secret/hide flags still control original-menu visibility. All 19 car physics paths (including six-wheel and magic), 19 maps and selected weather/alternate environments are connected; graphics remain demand-loaded. Sky geometry/UVs come from the original sky source, and visual environment flags now match the original physics flags. Remaining precipitation/headlight/reflection/ambient-audio and challenge/progression gaps are explicit in [CONTENT_CATALOG.md](CONTENT_CATALOG.md), not replaced with redesigned effects.


## Weather and lights (milestone 17)

Original precipitation/screen-drop routines and authored rain/Snow definitions are now active. Lightning uses original probability/envelope/color semantics with isolated presentation randomness. Headlights use original layered stencil cone geometry/masks/blending, plus original dot lights and wet light sprites, not a redesigned receiver decal. A restricted PICT path preserves original planar alpha instead of drawing square snowflakes. [WEATHER_LIGHTS.md](WEATHER_LIGHTS.md) records remaining reference-clipping/calibration/audio/reflection limits and exact physics/RNG isolation tests.


## Missing main-menu modes (milestone 18)

Original Time Trial, Challenges and About now run instead of being disabled. Challenge scoring/requirements/unlocks remain in `source/challenges.cpp`; the host returns actual eligible human completion frames and persists its original progress mask/records locally. Unlimited Time Trial uses the original run-up/checkpoint counters and existing weather-scoped local PB storage. Original credit text/font/scrolling are retained. Multiplayer, replay demonstrations and ghosts remain disabled. See [MENU_MODES.md](MENU_MODES.md).


## Recorded playback and ghosts (milestone 19)

Challenge demonstrations use original `.sredlog` packets, not newly driven AI. Original replay-aware car physics, logging cadence, packet quantization, lap hooks, ghost motion and additive material semantics are connected through a checked offline adapter. Saved ghosts are scoped to data/ruleset/setup and never count as live results. Automatic replay camera choreography remains unported rather than replaced with invented behavior. [REPLAYS.md](REPLAYS.md) records format limits, storage bounds and native/wasm/browser proof.


## Original inputs and camera calculation (milestone 20)

Browser input now normalizes digital actions and standard-gamepad axes into the original controls, including kickdown/full throttle, manual clutch/gear changes, horn and indicators. Original Controls and supported Gameplay preferences are enabled. Quick edge retention bridges events between fixed 75 Hz ticks without introducing repeated held shifts. `CalcCamera` is reused for chase/cockpit/wheel/side/tripod/top-down/free views on an isolated camera/road-cache/RNG snapshot; portable cockpit copying uses the destination matrix size rather than overwriting it. Camera changes pass exact human-pose/gameplay-RNG isolation checks. Original model wheel transforms and vehicle force equations are unchanged.

Standard controllers are not arbitrary HID/wheel support; legacy calibration/force feedback, network chat/taunts and OS media controls remain unsupported. Camera calculation reuse is not proof of complete original-Mac cockpit/rendering parity or automatic replay-camera choreography. See [INPUTS.md](INPUTS.md).


## Original driver rendering (milestone 21)

The original seated model/materials are no longer omitted. `CarRenderDriver`'s pose equations are shared with the browser, including steering-wheel reach, handbrake reach and the original timed shifter override; its six-sided arm strips are converted to dynamic triangles. The authored steering-wheel quad/texture and animation are connected. Visibility follows original no-driver/cockpit/menu/ghost rules, within the provisional browser rendering pipeline. This adds no physics or RNG effects and is not a claim of full Mac lighting parity. See [DRIVER.md](DRIVER.md).


## Multi-opponent grids (milestone 22)

The port's artificial one-AI cap is removed in favor of the original five-AI normal / eleven-AI big-race menu rules and twelve-player arrays. Each selected opponent retains its own original physics/AI entity, car/paint, grid slot, rendering and audio. Grid initialization retains original stagger/side and initial overtaking rules. Shared original force equations, AI and 75 Hz stepping are unchanged. Remaining AI can finish after the human, rather than freezing with the human's result.

Ghost rendering no longer shares an identity with live slot two, and local PB metadata includes the full ordered grid without reclassifying legacy solo/one-AI times. Multiplayer, universal device performance, lockstep trajectories and multi-car recording playback are not claimed. See [AI_GRID.md](AI_GRID.md).


## Original non-Simulation gameplay modes (milestone 23)

Arcade, Turbo Arcade and Strict no longer have an adapter-level menu/runtime ban. The original simplified human physics and Turbo controls/engine changes, or Strict's original Simulation/collision path, are selected through the original game-mode field before initialization. No substitute force model or speed multiplier was added. Original AI and fixed 75 Hz timing remain unchanged. Local timing/ghost scopes include mode; Simulation saves retain their old identity, and replay headers/loops preserve non-Simulation modes. Rendering parity and cross-platform lockstep remain separate limitations. See [GAMEPLAY_MODES.md](GAMEPLAY_MODES.md).


## Recorded menu backgrounds (milestone 24)

The original `showReplays`/menu layering path is active after a recorded session, rather than a static-only fallback or freshly run AI. Captured quantized motion includes all live cars and moving solids, with original replay stepping and role-dependent physics. Background camera selection follows the original policy using an isolated cosmetic stream. Native menu world/RNG state is restored after background work, and original menu sounds/UI remain separate from replay audio/HUD. Reload/startup attract selection and general multi-car disk replay interchange remain outside this milestone. See [MENU_REPLAYS.md](MENU_REPLAYS.md).


## Authored opponent colors (milestone 25)

The portable startup no longer discards authored opponent car/paint defaults. `opponentColors` is parsed as an integer, consistent with the data format and original config writer, rather than ignoring numeric palette indices as malformed filenames. Original random color selection on cycling cars and retained session choices remain authoritative; there is no new per-race reroll or physics/RNG change at initialization. See [AI_GRID.md](AI_GRID.md).
