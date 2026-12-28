# SH1DSi — Engine Validation and Optimization Plan

**Prerequisites:** Run local checks throughout; complete the performance gate after the relevant existing Act 1 milestones. **Goal:** Establish repeatable correctness and DSi resource budgets before broader expansion.

## Ground rules

- Follow AGENTS.md. Run focused checks first and reuse valid checkpoints; full-route replays are acceptance tests, not routine tests.
- Keep one-off probes, instrumentation and replay harnesses on diagnostics/dsi. Keep only small permanent regression tests on master.
- Do not fetch or commit game data, firmware or generated runtime assets. Use synthetic fixtures for local host tests. CI improvements are not a current milestone priority. Do not sacrifice quality or alter behavior without a measured reason.

## 1. Local regression verification

**Why:** Fast local tests catch core regressions before expensive emulator replays.

- [ ] Run local ROM builds and asset-independent host checks with the installed toolchain. Use focused melonDS DSi checkpoints for runtime behavior.
- [ ] Cover fixed-point math, collision, inventory, checkpoint encoding/validation, sector selection, manifest completeness, event transitions and audio handle ownership with small deterministic fixtures.
- [ ] Include malformed/truncated data and boundary cases. Avoid fixtures derived solely from current implementation output.

**Done when:** Local builds and host tests catch core regressions, with affected behavior checked in melonDS.

## 2. Timing and resource stability

**Why:** Main simulation, player updates, rendering, music and SD reads use different clocks; blocking loads may discard simulation time or desynchronize subsystems.

- [ ] Document clock domains, intended rates and pause/load policy. Measure tick debt and discarded time, input consumption, event ordering and audio synchronization.
- [ ] Correct demonstrated timing inconsistencies while preserving intended update cadence. Avoid replacing all clocks with one fixed frame rate.
- [ ] Measure peak main RAM, heap fragmentation, VRAM/palette usage, polygon/vertex counts, audio contention and emulated SD read/swap latency; do not claim these are physical hardware results.
- [ ] Exercise existing worst-case scenes with interacting systems enabled, repeated transitions, menus, save/restore and restart; identify resource leaks or growing allocations.
- [ ] Profile first, then optimize only measured bottlenecks. Preserve fixed-point math, culling, batching and sector prefetching.

**Done when:** Resource margins and timing distributions are recorded, and demonstrated instability is corrected or bounded.

## 3. Act 1 acceptance coordination

- [ ] Reuse the active Act 1 plan's existing stress and segmented regression gates; do not duplicate full-route replays.
- [ ] Compare representative frame intervals with the documented reference baseline. Report median, worst interval, dropped ticks and load stalls separately.
- [ ] Distinguish host and melonDS results from physical hardware claims. Defer physical DSi/DSpico checks for now and list them as pending.
- [ ] Update PORT_STATUS.md with concise results, remaining blockers and the next three actions; archive older diagnostics per AGENTS.md.

**Stop gate:** Report architecture readiness, regression results, measured limits and unresolved issues. Wait for approval before expanding beyond the active campaign scope.