# Original shadows and collision sparks (milestone 29)

Both differences reported from memory were present in the browser port, confirmed against the original checked-in game code—not inferred from appearance.

## Collision sparks

`source/collision.cpp::MakeSparks` originally passes `amount*kFrameTime` to `ParticlesCreate`. The portable branch instead passed `amount` directly, based on an incorrect assumption that *every* caller already applied the time factor. At 75 Hz this requested **75 times** the original quantity, before stochastic rounding and safety caps. Ground-contact calls supply a per-second rate; some other original collision callers already multiply by frame time. Those original quirks/call sites are preserved, not rebalanced.

The portable override is removed. Original spread, velocity, gravity, lifetime, dimensions and stochastic rounding remain intact. Safety limits (128 per creation / 4096 allocated) and isolated cosmetic RNG remain; gameplay RNG is never consumed by particles.

The browser also incorrectly used additive blending for sparks and replaced their two crossed quads with a single camera-facing streak. All velocity-rotated particles now follow `particles.cpp::DrawParticleList`: crossed quads, camera-relative orientation, world-speed length (`0.2` scale), original UVs, cumulative `multi` offsets, and ordinary `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` blending. Original particle-list ordering and fixed-function vertex-color clamping are restored. Rain uses the same geometry adapter rather than a separate special case.

## Shadows

The old browser shadow was an invented smooth radial decal fitted around each car's wheels, projected onto sampled road points, with height-dependent fading. None of that is the original shadow algorithm. It has been deleted.

`platform/shadow_runtime.cpp` adapts these original routines to a GPU-independent triangle stream:

- `models.cpp`: face-light classification, material `DisableShadow`, authored flat-shadow meshes, ordinary model silhouettes and caps, near-vertex `0.99` shrink / flat-mesh `0.05` bias, z-pass/z-fail choice and extrusion.
- `rendercar.cpp`: authored `shadowModel` fallback, installed graphical add-ons, wheel exclusions, original 12-sided wheel-volume strips and wheel transforms (including suspension, steering, rotation, tilt and squared layer zoom).
- `renderframe.cpp` / `stencil.cpp`: car and solid-scenery casters, cockpit-car-hidden exclusion, environment/map light direction, minimum extrusion lengths, four near (<30 m) quality layers and one far pass, authored shadow color/intensity, stencil masking and alpha compositing. Ghosts do not cast shadows.

`browser/shadows.h` uploads those volumes to WebGL 2 and preserves original front/back increment/decrement rules. The volumes shadow depth-buffer surfaces, not just an approximate ground receiver. Color/depth/stencil state is restored, including on errors. Parsed model caches are bounded to 64 MiB, cleared on asset remount and validated before a shadow-enabled race starts. Rendering uses local road-query cache indices and cannot mutate physics or gameplay RNG.

### Scope and remaining limitations

This restores source-derived **geometry and full-quality shadow behavior**, not a claim of pixel-identical Mac/OpenGL output. The browser's general projection, frustum/near-plane edge handling, transparency and lighting still have known differences. Original automatic frame-rate quality adaptation and Video quality controls are not restored: shadow quality currently uses the original full-quality four-layer policy. Scenery is conservatively distance-bounded; malformed/excessive plug-in shadow data fail explicitly. The generated `?packages=0` diagnostic bundle lacks original model blobs, so it cannot render these stencil shadows; no substitute blob is drawn. Normal original-package mode is the supported path.

## Verification

- `build/sanitized/shadow_runtime_test data.redplug`: compiles the **actual original** `ModelShadowPassZFail`, `ModelShadowPassZPass`, `CalcFaceSides` and wheel-strip function into a vertex-recording test oracle. Only obsolete rvalue-address syntax is mechanically adapted. All stock car body/shadow meshes match the new world-space triangle stream within `0.0001` units, with rotated transforms, two zooms and near/far camera positions. It also prepares scenery shadow assets on all 19 maps, checks wheel strips with both light-side signs, compares spark emission/metadata to a direct original-rate call, and checks crossed-quad dimensions/UVs/camera velocity/multi and state/RNG isolation.
- `tests/browser_shadows.cjs`: real stencil pixels and car/scenery/wheel geometry counters, near/far layers, stable paused physics/RNG, toggles, no GL errors. The daylight fixture changes thousands of pixels **only darker**, never brighter.
- `tests/browser_ground_effects.cjs`: persistent original skid strips and one-/two-car stencil shadows.
- Existing weather/headlight, plug-in import/recovery and actual human plug-in driving checks remain in use. No real-time full-lap repeat is needed for these cosmetic corrections.
