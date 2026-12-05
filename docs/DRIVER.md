# Original driver (milestone 21)

The original package's `driver.mdl` is seated at each car's authored `driverPos`, using the car's actual world transform. Its original textures are demand-loaded and shared between cars/paints, not replaced with a new character.

The arm pose calculation has been extracted intact from `CarRenderDriver` into shared, read-only `CarDriverPose`. The original renderer calls the same calculation. The browser converts the original two six-sided, 0.04 m-radius bent-arm strips to triangles and streams the live steering/handbrake/gear-change pose. The 0.3-second shifter animation still takes precedence over handbrake reach. The original steering-wheel texture/quad, wheel angle, radius and steering turns are also restored.

Original `noDriverModel` behavior remains: 0 draws the model and arms, 1 draws neither, 2 draws arms only. Original menu car previews do not acquire a driver. Ghosts omit the driver; normal actors with original `kControlTypeNone` also omit it. Recorded backgrounds now retain the original human/AI role for driver rendering, without running fresh control decisions. Inside-driver/cockpit-hidden views retain their visibility restrictions. Existing glass alpha/depth sorting renders the driver through the windshield, rather than compositing a character over the car.

This is visual-only: no vehicle force equations, wheel physics, 75 Hz timing, collision, car pose or gameplay RNG were changed. It does not claim complete original-Mac lighting/reflection parity. Browser material lighting remains provisional.

## Focused checks

- `driver_runtime_test` under ASan/UBSan and wasm: steering, handbrake and shifter reaches; both seating sides; no-driver/arms-only rules; finite 216-vertex geometry; exact physics/entity and RNG isolation.
- `tests/browser_driver.cjs`: actual stock `driver.mdl`, arm draws and steering-wheel graphic; unchanged wheel part IDs; real windshield-pixel differences with the driver enabled/disabled; cockpit hiding and GL.
- Existing focused original-menu, render-alpha/lighting, input and ghost checks pass. No full-lap browser regression was needed.
