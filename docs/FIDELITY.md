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
Milestone 13 compiles original text, race displays, gauges/panels, background fade
and escape selection code with explicit portability guards. The adapter captures
legacy 2D GL commands for WebGL and bridges browser time/input/texture metadata.
Blocking main/selection/options menus and broader game services are not ported yet.

## Next implementation order

1. **Done, milestone 13:** original font/text drawing, gauges/race HUD, pause/results/escape displays and original escape selection handler, with native/wasm/browser tests. Redesigned race HUD removed.
2. Restore original main menu, car/track selection and options with browser-safe waits.
3. Audit provisional renderer/audio behavior and defaults against original source,
   screenshots and, if available, the original executable. Resume content expansion
   only when it supports that restoration path.

The original in-game UI is now running, but the original main/selection/options
menus are not. Source-code reuse is not proof of pixel-identical original-Mac
rendering: visual/reference comparison and adapter limitations still need review.
