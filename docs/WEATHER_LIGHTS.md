# Original precipitation, lightning and lights (milestone 17)

This supersedes milestone 16's missing precipitation/lightning/headlight passes.
Select **Rain** or **Moonlight** through the original map menu. **Rain** on Snow
Track selects the original `snow.senv`. The browser's **L** key feeds the original
`kInputLightButton`/edge-triggered drive-light flag; headlights also enable at race
start when the original environment requests them. This is not a new game mode.

## Source behavior restored

- `source/particles.cpp` now runs its original `CreateEnvironmentalParticles`,
  screen-drop creation/movement and particle lifetime routines in the portable
  build. Authored amount, spread, velocity, height, size, lifetime, texture and
  alternate Snow definition are used. Rain uses the original two crossed quads,
  velocity-relative orientation and five cumulative offsets; snow uses camera
  billboards. Existing bounded limits remain 4,096 live world particles, 128 per
  emission batch, 25 screen droplets. The original source itself bounds screen
  droplets at 25. Particle toggling/reset clears both lists.
- The renderer supplies a **separate camera snapshot**, temporarily installed only
  while processing cosmetic particles. Presentation never repoints the gameplay
  camera permanently or modifies the car/road-index cache. Tunnel `soundEcho`
  surfaces fade environmental particles with the original 10/sec ramp. Invalid
  surface indexes are guarded (including the original surface-zero ambiguity).
- A small platform adapter carries `gameframe.cpp`'s authored flash probability
  per 75 Hz tick and ten-tick envelope. `sky.cpp`'s four-corner additive flash
  colors and `renderframe.cpp`'s white ambient/diffuse flash reach the GPU. Weather
  timing and corner colors use independent cosmetic randomness, not `RandomFl`
  from vehicle/AI physics. Colors are stable at a paused physics frame; original
  pause-menu fade animation still runs. Race exit/reset clears the flash.
- The headlight backend follows `lights.cpp`/`stencil.cpp`, **not** a projected
  road decal: 16-section closed cones, original positions/directions/sizes,
  6.5×size length, six authored quality layers and destination-color modulation
  with `spotLightColor`. World depth and stencil limit receiving surfaces.
  As in the original cone pass, the viewed car's spots and solid scenery spots
  contribute; opponents still get their original dot lights.
- Original on/off masks, braking/reverse/drive-light flags, directional and
  specular dot visibility, original particle glow texture and reflective-surface
  light streaks are connected. Solid scenery uses its authored timed light masks.
  Local ground queries never alter an entity's physics cache. Stencil, color,
  depth, blending, winding and texture-unit state are restored for glass/UI passes.

## Image issue found during visual verification

The uncached stock `snowflake.pct` contains **white RGB plus a planar alpha mask**.
ImageMagick discards that QuickDraw alpha, producing white squares. A restricted,
checked PICT `DirectBitsRect` decoder now preserves the original four-channel,
32-bit planar PackBits pixels for a single unscaled full-image copy. It does not
invent a color key or replacement snowflake. Bounds, row lengths, run lengths,
channel layout and trailing operations are checked; other PICTs retain the existing
importer. Synthetic transparent/opaque pixel and truncation tests cover this path.
Rebuild the assets with the frontend; manifest schema remains v7.

## Evidence and limits

`tests/weather_runtime_test.cpp` verifies original rain/Snow metadata, bounded
lists, screen-drop cleanup, tunnel fading, flash timing/colors and **exactly equal
physics snapshots and gameplay RNG** with cosmetic particles enabled/disabled.
Native and wasm run this against the stock namespace. `tests/browser_weather.cjs`
checks real light-pass pixel changes, L toggling, rain/camera drops, wet reflections,
natural seeded lightning at the authored rate, paused state/pixels after the
original pause fade settles, Snow alternates, GL errors and cleanup. Screenshots
are generated under ignored `build/proof/weather-*.png`.

The backend is still provisional, not Mac-reference pixel-parity certification.
Legacy camera/frustum-edge stencil clipping has not been matched against a Mac
reference; the browser renders the original closed cone volumes through its own
near/far planes (the legacy source itself leaves some near-clip cases unimplemented).
Six cone layers are currently fixed rather than exposed through unported graphics
quality controls. Reflection **light sprites** are restored, not the full original
scene/environment reflection pipeline. Environmental rain-loop/random thunder
**audio**, lens flares and raw3d speed-blur interpolation
remain separate work. Vehicle force equations, 75 Hz physics and racing wheel
transforms have not changed.


## Environment-indexed baked lightmaps (follow-up)

Mountainside Moonlight exposed a separate bridge bug: the second material of
multitextured models was always bound to its unnumbered image. Original
`UseMaterial2` selects `FileGetIndexedReference(mat2->texRef, gEnvironment->envFlags)`.
The bridge now resolves those variants on demand and binds them independently of
base-material paint variants: `#4` for Moonlight, `#2` for Rain/Snow, `#1` for Sunset,
and `#8` for Daylight when supplied (otherwise the original unnumbered fallback).
No replacement lighting values or physics changes were made. Texture bindings
change without rebuilding/reuploading track geometry; second-material wrapping is
preserved. Original lightning also temporarily bypasses baked lightmaps, which is
now respected.

`tests/browser_lightmaps.cjs` checks Mountainside's authored variants/native GPU
bindings, missing-variant daylight fallback, actual terrain pixels with only the
baked sampler changed, and repeated environment changes with no new meshes/GL
errors. Focused renderer/content/menu bridge tests pass; no full-lap run was needed.

Milestone 29 restores model/wheel stencil shadows and original spark emission/rendering; see [SHADOWS_SPARKS.md](SHADOWS_SPARKS.md).
