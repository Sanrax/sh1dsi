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

1. Extend the linked replay through the Otherworld puzzles, Split Head, restored school, church and bridge.
2. Bring more authored facing and item triggers into the shared dispatcher.
3. Verify mixed encounters and resource peaks and measure streaming and notebook writes on physical DSi.

Use saved replay milestones for routine development and run the whole route before merging a completed route milestone. Keep successful output compact. Preserve the existing playable path while extending verification.

## Recent verification

- The linked production run reached the Otherworld from a fresh piano start after two cold loads, preserving both medallions, the Chemical and two medical supplies.
- A focused run matched the original Otherworld intro's settled player pose and collected the Rubber Ball. Another retained the Picture Card after touch use opened West Hall.
- Manifest version 12 covers ten extracted facing points. The latest regeneration reproduced the other 88 assets byte for byte.

See [port status](PORT_STATUS.md) for current scope and the [verification archive](VERIFICATION_ARCHIVE.md) for detailed historical evidence. Keep the archive out of routine session reads.
