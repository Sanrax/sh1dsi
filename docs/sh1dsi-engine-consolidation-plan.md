# SH1DSi — Engine Consolidation Plan

**Baseline:** master (02ec548). **Goal:** Remove foundational state and lifecycle coupling before further campaign expansion. Recheck findings against current HEAD before acting.

## Ground rules

- Follow AGENTS.md and the active Act 1 plan. Preserve existing gameplay, controls, presentation and fixed-point behavior; do not add campaign content in this task.
- Work in small buildable commits. Do not rewrite functioning subsystems, add a general-purpose framework, or optimize without evidence.
- Use focused local host checks and existing melonDS diagnostic replays. Keep large harnesses on diagnostics/dsi, update PORT_STATUS.md, and avoid repeated full-route tests.
- Old development saves need not remain compatible. Keep converter/runtime schema changes together.

## 1. Persistent game state

**Why:** Persistent data is split between GameState and module globals; the legacy flag banks are nearly full and save validation assumes specific pickups.

- [ ] Audit persistent fields in game_state, pickup, doors, props and event modules. Make GameState the authority; use named existing event IDs where suitable, without inventing mappings.
- [ ] Migrate legacy flags and duplicate persistent state incrementally. Keep transient animation, audio and resource state local to modules.
- [ ] Remove location-specific inventory validation assumptions (e.g. shotgun ammunition tied to two pickups); retain meaningful structural and bounds checks. Centralize save validation and bump the schema if needed.
- [ ] Test reset, collection, unlocks, save/restore and return to title. Preserve the dual-generation checkpoint mechanism.

**Done when:** Persistent state has one owner, valid current saves round-trip, invalid records are rejected, and a fresh session does not inherit state.

## 2. Session and room lifecycle

**Why:** startGame() and changeRoom() use different initialization paths, risking missing resources on Continue and stale state on restart.

- [ ] Share room resource initialization/teardown between New Game, Continue and ordinary/scripted transitions.
- [ ] Pass an explicit entry reason; separate resource loading from one-time event activation. Ensure cancellation and failure cleanup are consistent.
- [ ] Decouple shared player assets from the music room package. Regenerate the manifest with the new format.
- [ ] Verify cold load, normal transition, repeat entry and return-to-title/restart using existing supported locations.

**Done when:** Equivalent room state loads equivalent required resources regardless of entry path, and one-time events are not replayed accidentally.

## 3. Targeted correctness fixes

- [ ] **Audio:** Fix stale/preempted ambient loop handles in main.c and church_bell.c using audioOwnsChannel(); test channel starvation, reacquisition and cleanup.
- [ ] **Manifest:** Verify required asset completeness on host and device against a shared generated contract. Test missing entries, mismatched schemas and same-size corruption. Retain fast startup; full CRC verification stays on host or optional.
- [ ] **Bounds:** Audit fixed-size tables and event ID access. Fail explicitly on invalid input; record remaining capacity limits for the scalability plan.

## Acceptance gate
- [ ] Build the ROM and validate the matching asset package. Run focused host tests and existing affected melonDS DSi checkpoints.
- [ ] Record separate build/host/melonDS evidence, unresolved blockers and deferred hardware checks in PORT_STATUS.md.
- [ ] Stop and report readiness for the scalability plan. Do not expand content or undertake unrelated cleanup.