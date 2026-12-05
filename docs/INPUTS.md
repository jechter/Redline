# Original driving inputs (milestone 20)

Use **Options → Gameplay Options → Transmission: Manual** before racing. Manual starts in neutral; **E shifts up, Z/Q shifts down**, including reverse below neutral. The original clutch/gearbox routines handle the changes—there is no replacement browser drivetrain.

**Shift is Full Throttle**, the original kickdown/traction-control override, not an invented boost. Ordinary W/Up retains the original throttle assistance. Automatic remains the default.

## Default keyboard controls

| Action | Key |
| --- | --- |
| Gas / brake | W or Up / S or Down |
| Steer | A/D or Left/Right |
| Handbrake | Space |
| Full throttle | Either Shift |
| Shift up / down | E / Z or Q |
| Lights / horn | L or F / X or H |
| Left / right indicator | Comma / Period (hold) |
| Camera | C; hold to enter free camera |
| Look back | B (also Meta where the browser permits) |
| Replay car view | V |
| Replay slow motion | Backslash (hold during playback) |
| Pause / original escape menu | P / Escape |

C follows the original camera-cycle rules: chase, close and cockpit-hidden normally; wheel, side, tripod and top-down views also become available in replay/post-finish or with the original all-cameras configuration. Free-camera orientation uses arrows; Space moves forward. Original `CalcCamera` runs on a private snapshot with its own cosmetic RNG and road index, so camera changes cannot change the car pose or gameplay RNG. Dragging the browser inspection camera disables the original camera until C is pressed again. Automatic replay-camera choreography remains unported.

## Rebinding and persistence

The **original Options → Controls** screen is enabled, not replaced with a browser form. Select an action and press a replacement key or controller button. Escape cancels; Delete/Backspace clears the action's key and button. Replacing a primary keyboard key disables that action's old convenience aliases. Explicit duplicate assignments retain the original warning/behavior; a physical key may activate more than one action.

Keyboard bindings, gamepad buttons, transmission and default camera are saved locally for this browser/origin. Existing five-/six-value menu preferences remain readable. Malformed/newer binding data is left untouched, with session-only changes rather than overwriting it. Browser/OS-reserved shortcuts cannot be guaranteed to reach the game. R (diagnostic restart) and M (mute) yield to custom gameplay bindings; F2 remains reserved for browser tools.

## Standard gamepads

The first connected controller reported with browser mapping `standard` is supported:

- Left stick: original steering input (8% deadzone).
- RT/LT: independent gas/brake; simultaneous pedals remain independent.
- A: handbrake; B: full throttle; X: horn; Y: lights.
- LB/RB: shift down/up; Back: camera; Start: pause.
- Left/right stick clicks: replay car/look back; D-pad left/right: indicators.
- Original menus: D-pad navigation, A confirm, B back/cancel. Escape dialogs also accept those buttons; held buttons/pedals must be released after dismissal before driving resumes.

The Controls menu can change digital button assignments, including additional standard-device buttons. Unknown mappings are neutral rather than guessed. Arbitrary wheels, axis calibration/rebinding, WebHID and force feedback are **not** implemented; the old Analog Controls screen stays disabled. Some browsers expose controllers only after a button press.

The browser-tools driving buttons also include full throttle, gears, horn, lights, camera and look back. Touch actions do not depend on physical keyboard remapping. Focus loss/tab hiding pauses and clears input; disconnect clears axes/buttons. Short gear/light/camera taps survive between 75 Hz ticks, without turning a held shift into repeated changes. Horn uses the original car's sample/pitch and stops on release.

Network chat/taunts, multiplayer and old iTunes/OS controls remain unavailable. This is offline gameplay-input support, not a claim that every historical device or service is restored. The provisional renderer/audio limitations still apply to camera views and sound.

## Focused verification

- `node tests/input_test.cjs`: defaults, remapped aliases, standard controls/pedals and invalid/disconnected-device neutrality.
- `input_runtime_test data.redplug` under sanitizers and wasm: manual neutral/forward/reverse, held/quick shifts, full throttle, horn/indicators, simultaneous pedals, invalid/clear axes and all camera modes with exact pose/RNG isolation.
- `tests/browser_inputs.cjs`: original transmission/Controls flows, persistent reload, actual manual launch, quick/held shifts, horn release, camera/look back, mocked gamepad pedals/disconnect/escape dialog, touch full throttle after rebinding, blur cleanup and GL.
- Existing focused menus, original UI, recordings and ghosts pass. Native/wasm road, car, collision/lap and AI traces remain within their existing tolerances. No repeated real-time browser laps were needed for this input change.
