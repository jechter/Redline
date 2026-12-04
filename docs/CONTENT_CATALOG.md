# Complete stock catalog (milestone 16)

**Update:** [milestone 17](WEATHER_LIGHTS.md) restores the precipitation, lightning and layered stencil headlights described as missing below. Remaining parity/audio limits are tracked there.

The native package directory now drives content discovery instead of a fixed
three-car/two-track whitelist. Stock `data.redplug` contains:

| Content | Count | Original presentation |
| --- | ---: | --- |
| Cars | 19 | Authored challenge requirements/secret flags still apply. |
| Track definitions | 19 | Six normal race courses; 13 hidden challenge/training definitions. |
| Selectable `.env` files | 4 | Daylight, Moonlight, Rain, Sunset. |
| Additional `.senv` files | 2 | Snow is Rain's alternate on maps with `useAltEnv`; showroom is for car selection. |

**Loading a catalog does not mean uploading all its graphics.** The whole archive
is indexed as before. Car/paint geometry, track objects and sky textures are
prepared/uploaded when selected, and GPU geometry is shared across paint variants.
The normal main menu does not preload a race track's GPU assets. Temporary decoded
raw bytes are released after copying/preparing graphics so exploring the catalog
does not unnecessarily exhaust the raw-cache budget. Existing whole-archive local
caching and Mac loopback forwarding remain available.

## What now works

- Original main-menu car/map/weather selection uses the full supported directory.
  Original **locks and hiding remain intact**. No challenge progress is fabricated.
  Browser diagnostics offer all 19 cars/maps for testing, including hidden ones.
- The six-wheel Drag Racer uses six authored wheel definitions/transforms. The Time
  Machine dispatches to the original `CarPhysicsEntityMagic`; engine validation is
  not incorrectly applied to this engine-less physics path. Initial add-on graphics
  are included. No force equations, 75 Hz cadence or existing wheel transforms were
  rewritten.
- Point-to-point maps target one stage, as in the original map selector. Original
  checkpoint and `needsToStop` finish rules remain in `gameframe.cpp`. Hidden
  definitions are not substitutes for their unported challenge scripts/goals.
- Selected environments now reach the original `LoadEnvironment`, surface table,
  visibility, gravity/air and map-environment paths instead of forcing Daylight.
  Rain on Snow Track resolves to `snow.senv` through the original alternate logic.
- Visual objects use **the same effective `envFlags` as physics**. The old preview
  incorrectly filtered objects using Sunset's `0x01` while physics used Daylight's
  `0x08`; that discrepancy is fixed. Authored sky faces, map sky overrides, map fog
  range/color and environment/map directional-light fields reach the GPU backend.
  The sky cube's coordinates and UVs come from `source/sky.cpp`.
- Weather is included in local PB keys. Existing daylight keys/records remain
  compatible; rain/night/sunset cannot replace daylight times. The reduced
  `packages=0` generated control uses separate profile/options keys to avoid
  overwriting full-catalog saves.
- Asset/race requests are handled exactly once per request ID. Delayed native
  acknowledgement previously allowed the host's polling loop to execute the same
  handoff twice; a forced-delay browser test now covers that race.

## Still not full original renderer/challenge parity

Enabling the environments is **not** a claim that every weather effect is restored.
The original rain/snow precipitation rendering, lightning, full stencil headlights,
reflection passes and ambient environmental audio remain unfinished. Night sky and
lighting are active, but the missing headlight pass matters for original night
presentation. Fog oscillation and the calibrated renderer still need reference
validation. Raw 3D wheel textures currently use the first original slice; original
speed-blur/volume interpolation is not restored. No cosmetic substitutes were added.

Browsers still cannot directly import arbitrary uncached legacy PICT/TIFF images.
Manifest **v7** includes checked full-resolution fallbacks for the uncached **base**
images needed by the expanded catalog (including the Maserati interior); plug-in
replacements never silently use those stock fallbacks. Rebuild frontend and assets
together with `./scripts/build_web.sh`. The fallback manifest has 123 generated
meshes and 249 textures; the static output including the original archive is about
365.5 MiB. Runtime loading remains demand-driven, not a transfer/upload of all of
that output at startup. The legacy banner placeholder remains a separate known
limitation.

## Verification

- Native/ASan/UBSan CTest: 20/20, plus full stock integration runs.
- All 19 cars run 750 fixed physics ticks, including six-wheel/magic paths.
- All 19 maps × four environments × both directions run finite-state start/drive
  tests. These short checks do not claim full-race acceptance for every combination.
- Original AI physically completes each of the six normal courses with Mini; no
  teleports or replacement force model. Quarter Mile completes in both directions.
  A separate controlled fixture verifies the original stop-to-finish gate.
- Native and Node wasm pass those fixtures. The new courses can amplify normal
  native/wasm floating-point differences (Snow: 97.307 vs 98.027 s in this run);
  do not apply the earlier two-course 0.200012 s fixture bound to all new courses.
- Browser tests enumerate/render all stock cars and track geometry, drive six-wheel
  and magic cars, check effective weather/surfaces/visibility, Snow alternates,
  distinct authored skies, lazy preparation, GL errors and non-loop targets.
- Existing original UI, stock mip pixel, cache/import, profile, particle/audio,
  transparency, track/direction and original-menu regressions remain covered.

No supplied third-party package has been declared universally compatible: the
synthetic separate-package test still covers the importer, and real samples should
be tested against the remaining renderer/codec limits.
