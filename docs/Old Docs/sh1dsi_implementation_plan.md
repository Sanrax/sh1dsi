# Silent Hill DSi engine improvement plan

Establish a maintainable PS1-faithful engine before extending the campaign beyond Orridge Bridge. Use the latest commit on the [upstream decompilation’s default branch](https://github.com/shdecompilations/silent-hill-decomp) and the USA 1.1 disc as behavioral references. Record the exact upstream commit used for each change or comparison so results remain reproducible.

## Acceptance criteria

1. **Persistent game state.** Current saves preserve health, inventory, equipment, ammo, difficulty, location, event flags and relevant enemies across cold loads. Interrupted writes retain an earlier valid generation. Version 5 has passed the host recovery fixture at all 524 partial-write lengths and targeted DLDI and console SD cold loads.
2. **Inventory and controls.** The bottom screen exposes selection, quantity, examination, use, equip and reload through shared item APIs. Original key retention, medical consumption, movement, run, sidestep, quick turn, map and search controls work across the existing route. The touch inventory and controls have focused coverage. Full-route coverage remains open.
3. **Camera.** Existing and new rooms use extracted road data through the shared evaluator. Compare eye and watch coordinates, switches, arrival framing, stationary turning and smoothing with the PS1 in both directions. The legacy doorway and chase tables have been removed. Shared roads and authored scene handoffs have targeted coverage.
4. **Map and event architecture.** Typical additions use map descriptors and event implementations with minimal edits to shared runtime modules. Preserve directed door metadata, locks, authored interaction triggers, lifecycle and resource ownership. Continue migrating player-triggered interactions from local checks. Keep conversion, packaging and runtime validation on one versioned manifest.
5. **Actors and combat.** Multiple species and weapons share lifecycle, movement queries and combat. Compare representative mixed encounters and recurring behavior with USA 1.1, including Split Head. Existing encounters and shared resource slots have focused coverage. Frame-by-frame enemy movement and reaction comparisons remain open.
6. **Resources and streaming.** Larger maps and multiple actors use shared VRAM, audio ownership, bounded loads, directional prefetch and boundary handling. Verify stalls and peak RAM on representative larger maps. Continue original fog, ambient audio, snowfall and flashlight work. Physical DSi measurements remain open.
7. **Verification and release.** Keep diagnostics on `diagnostics/dsi` and production on `master`. Preserve native 256 × 192 output and separate simulation timing from rendering. Verify continuous progression, reversals, combat, saves and cold loads through Orridge Bridge. Compare frame pacing, peak RAM, VRAM, geometry, reads and audio against the reference and measure on hardware when available.

## Current priorities

Follow the [engine completion checklist](sh1dsi_engine_completion_plan.md) and [port status](PORT_STATUS.md). Use focused subsystem checks until the segmented acceptance run. The [verification archive](VERIFICATION_ARCHIVE.md) holds earlier route measurements.
