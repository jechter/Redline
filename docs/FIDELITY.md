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
- The current web sidebar and custom canvas HUD are diagnostic scaffolding, **not**
  the target game UI. Retain diagnostics separately as needed while replacing the
  normal game presentation with the original UI.
- Approximate browser lighting/contact shadows and calibrated audio are provisional,
  not reference visuals/sound. Do not expand or beautify them as an end in themselves.
- Separate necessary portability/safety fixes from behavior changes. Review previous
  cosmetic changes (including the portable spark emission multiplier), calibrated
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
index. UI images/glyph textures still need to join the demand-loaded GPU assets.
Original UI files are not currently in the portable target: they depend on legacy
GL, OS input/time/screen services and wider game state. Merely enabling them in CMake
will not make the original UI work.

## Next implementation order

1. Port the original font/text and 2D UI drawing path with executable layout/texture tests.
2. Run the original gauges and race HUD, then original pause/escape/results displays;
   remove the redesigned HUD from the normal racing view once the replacement works.
3. Restore original main menu, car/track selection and options with browser-safe waits.
4. Audit provisional renderer/audio behavior and defaults against original source,
   screenshots and, if available, the original executable. Resume content expansion
   only when it supports that restoration path.

This document records the direction and source audit. It does **not** claim the
original HUD or menus are already running in the browser.
