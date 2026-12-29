# SH1DSi — Engine Validation and Optimization Plan

**Prerequisites:** Run local checks throughout; complete the performance gate after the relevant existing Act 1 milestones. **Goal:** Establish repeatable correctness and DSi resource budgets before broader expansion.

## Ground rules

- Follow AGENTS.md. Run focused checks first and reuse valid checkpoints; full-route replays are acceptance tests, not routine tests.
- Keep one-off probes, instrumentation and replay harnesses on diagnostics/dsi. Keep only small permanent regression tests on master.
- Do not fetch or commit game data, firmware or generated runtime assets. Use synthetic fixtures for local host tests. CI improvements are not a current milestone priority. Do not sacrifice quality or alter behavior without a measured reason.

## 1. Local regression verification

**Why:** Fast local tests catch core regressions before expensive emulator replays.

- [x] Run local ROM builds and asset-independent host checks with the installed toolchain. Use focused melonDS DSi checkpoints for runtime behavior.
- [x] Cover fixed-point math, collision, inventory, checkpoint encoding/validation, sector selection, manifest completeness, event transitions and audio handle ownership with small deterministic fixtures.
- [x] Include malformed/truncated data and boundary cases. Avoid fixtures derived solely from current implementation output.

**Done when:** Local builds and host tests catch core regressions, with affected behavior checked in melonDS.

The local diagnostics branch provides `bash "$TESTS/engine_checks.sh"` from the production checkout, with `TESTS` set to its diagnostics directory. The first group passed with only the source tree. It includes 289 integer headings with a host atan shim, interrupted notebook writes, inventory limits, combat contacts, mixer ownership and synthetic texture uploads. After `make -j4 sdcard`, add `--package` for the converted data, including truncated and out-of-bounds cases. The separate disc comparison checked all 254 transitions, 152 door ends and 26 interactions.

## 2. Timing and resource stability

**Why:** Main simulation, player updates, rendering, music and SD reads use different clocks; blocking loads may discard simulation time or desynchronize subsystems.

- [ ] Document clock domains, intended rates and pause/load policy. Measure tick debt and discarded time, input consumption, event ordering and audio synchronization.
- [x] Correct demonstrated timing inconsistencies while preserving intended update cadence. Avoid replacing all clocks with one fixed frame rate.
- [ ] Measure peak main RAM, heap fragmentation, VRAM/palette usage, polygon/vertex counts, audio contention and emulated SD read/swap latency; do not claim these are physical hardware results.
- [ ] Exercise existing worst-case scenes with interacting systems enabled, repeated transitions, menus, save/restore and restart; identify resource leaks or growing allocations.
- [x] Profile first, then optimize only measured bottlenecks. Preserve fixed-point math, culling, batching and sector prefetching.

**Done when:** Resource margins and timing distributions are recorded, and demonstrated instability is corrected or bounded.

### Clock policy

- The USA game loop uses elapsed scanlines and a variable VBlank interval. The port collects field input at VBlank and adds up to four 16,683 μs steps per iteration. It consumes new presses once, retains held input, and updates player movement every other step with a 33,366 μs Q12 accumulator. Room geometry is submitted on change. The keyboard updates sprites independently.
- Menus and blocking inspections suspend the field. Entry and scripted waits rebase the clock. A sector swap excludes the blocking interval but keeps fractional debt. Streaming reads one to four 8 KiB pages per update. The door timer includes preparation before enforcing the overlay wait.
- Music uses its own 16,667 μs counter, including in menus. After a gap over eight steps it resumes with one tick. Scene preparation or an explicit hold can delay the dialogue clock. Voice data streams up to 16 KiB per update. Probes compare each play request to its authored scene tick. Hardware output latency and audible balance remain unverified.

## 3. Act 1 acceptance coordination

- [ ] Reuse the active Act 1 plan's existing stress and segmented regression gates; do not duplicate full-route replays.
- [x] Compare representative frame intervals with the documented reference baseline. Report median, worst interval, dropped ticks and load stalls separately.
- [ ] Distinguish host and melonDS results from physical hardware claims. Defer physical DSi/DSpico checks for now and list them as pending.
- [ ] Update PORT_STATUS.md with concise results, remaining blockers and the next three actions; archive older diagnostics per AGENTS.md.

### Measurement notes

The existing USA 1.1 Beetle PSX traces used the owner's SCPH-7001 BIOS. The core reported a different hash from its expected 5501 image. Treat these as emulator references. At 59.94 Hz, after trimming 30 samples per end, street frames 4064–4803 gave 368 buffer changes separated by two VBlanks (33.367 ms). The seeded piano event at step 8 gave 1,322 intervals of one VBlank (16.683 ms) on frames 3048–4371. Each matched the game's uncapped count.

In visible melonDS 1.1 DSi mode, the local budget probe uses the system counter and a private virtual DLDI card. Compare consecutive submissions in the same room and event, separating load and menu resets. The active piano cursor gave 439 OAM intervals of 16.715/16.881 ms median/worst. The first school leg included 5,746 field steps, 22 catch-up steps and 143 input edges consumed once. Peak debt was 43.27 ms. No elapsed time hit the four-step cap. Explicit waits excluded 15.195 s and dropped 56.13 ms of accumulated remainder across resets. Music rebased nine times.

After opening skip, 300 snowflakes and player motion ran on opposite ticks. A stationary 13-second window gave 780 geometry intervals of 16.713/16.912 ms. Keeping the weather update but sharing the next player submission gave 389 intervals of 33.430/33.616 ms. The sighting passed with three on-time dialogue starts, 2,777 steps, zero clipped ticks and three sector swaps at 38.067/42.602 ms. Independent effects and event shots retain their own redraw requests. This compares pacing, not a matched-input movement trace.

Heap samples at room entry, sector swaps and every 32 submissions use mallinfo. Interior free space excludes the top chunk. Values are observed peaks and can miss short-lived allocations. Split Head with effects and shotgun fire reached 2,298,720 live bytes and 3,677 vertices / 995 polygons. The full intro measured 33.430/34.166 ms and combat 33.415/34.353 ms median/worst.

### Flashlight comparison

MAP1_S02 event 5, step 6 displays message 16. The USA trace at 740 VBlanks gave depth 2,377 in Q8, angle 1,926 per turn of 4,096 and target 2,519 in Q12. The previous DSi path omitted the streaks beyond depth 2,048 and clipped the halo against the torso. Host checks matched the original angle and distance function at ages 740, 970 and 1,440. The port now uses the original 16 streak directions, mask and half-difference filter.

On the isolated tower start, the DSi gave depth 2,377 and angle 1,925. Compare mean (R + 2G + B)/4 in rings about the peak at 0.8× PS1 pixel scale. At age 740 the two inner halo rings (4–6 and 6–9 DSi pixels) measured 161/128 against 164/134 on PS1. At 1,440 they measured 86/70 against 76/60. The brightest two-pixel radius at this oblique angle improved from 168 to 121 against 124. The scene peak rose from 2,509 vertices and 659 polygons to 2,541 and 667. All three cues, road 54 and walking passed.

Native A3I5 alpha approximates additive CLUTs. To avoid a synchronous framebuffer read for the PS1 white seed, front-facing sprites use the existing glow bias of 32 Q8 units. Thin occluders near the shirt and dim halo edges can differ. Recheck partial cover and flashlight toggles on hardware before signing off on the blend.

**Stop gate:** Report architecture readiness, regression results, measured limits and unresolved issues. Wait for approval before expanding beyond the active campaign scope.