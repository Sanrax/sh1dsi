# AGENTS.md — Silent Hill 1 Nintendo DSi Port

## Mission and working agreements

Build a native port of Silent Hill (PlayStation, 1999) for Nintendo DSi in TWL mode using BlocksDS and Wonderful. Preserve the behavior and presentation of the USA 1.1 release. Use the DSi CPU, extra RAM, hardware 3D and audio. DS Phat, DS Lite, PC ports and software PS1 emulation are outside scope.

- Follow the owner’s current task and pause requests. During an active implementation task, work autonomously in small, testable steps. A documentation or research request during a pause leaves the campaign paused.
- Start with Git status, recent commits, [port status](docs/PORT_STATUS.md) and the active plan linked there. The plan sets scope and acceptance criteria. Status records actual results and known gaps. Check the code and tests when the two disagree. Files in `docs/Old Docs/` are historical.
- Keep [README.md](README.md) accurate for installation, tested tool versions and controls. Maintain this file for durable engineering rules. Put current tasks and results in the plan and status. The agent maintains these files and the verification archive.
- Preserve normal campaign entry, progression and inventory acquisition. Keep development shortcuts separate. Seeded starts and test saves cannot establish normal progression.
- Follow the active plan’s milestone order, performance checks and stopping points. Report readiness before expanding scope.

## Original behavior is the specification

Use the [upstream decompilation](https://github.com/shdecompilations/silent-hill-decomp) pinned at `ecbb0d8e3881cf2f0cb9fa700f3bb1a74b6d34ce` and the verified USA 1.1 disc together. Preserve upstream notices and attribution. Keep DSi adaptations distinguishable from upstream logic. Record any intentional revision change.

1. **Trace the original first.** Identify the overlay, event or actor, its callers, shared helpers and the data they read. Follow execution from trigger to return of control. Include alternate paths such as failure, skip, re-entry and save restoration where relevant. Cite the source symbols and data records near the implementation or converter.
2. **Use original data and algorithms wherever available.** Extract authored tables, paths, triggers, animation keys, collision, attack records and audio cues deterministically. Validate layouts, counts, units and ranges. Preserve constants from code with their provenance. Avoid retyping disc tables, eyeballing values, guessed timers, scripted stand-ins and hand-tuned corrections when the original provides the answer.
3. **Preserve engine semantics.** Match update order, state transitions, flag lifetimes, timing, fixed-point scales, signedness, rounding, angle wrapping, interpolation, random draws and collision tests where they affect behavior. A source waypoint does not justify replacing the original movement controller with a timed linear path. Preserve the conditions that advance the event.
4. **Investigate gaps.** For incomplete or ambiguous decompilation, inspect the matching USA code, data and available assembly, then compare with an original PS1 run or synchronized reference footage. Resolve revision conflicts against the verified USA release. Other ports and guides can suggest leads. Never treat them as proof.
5. **Make deviations explicit.** A missing helper, implementation effort or an existing approximation is insufficient justification for another shortcut. Port the missing behavior when recoverable. If evidence is genuinely unavailable or a measured DSi limit prevents an exact implementation, isolate the smallest reversible fallback. Record the source checked, observed difference, reason, affected cases and a concrete replacement test in the active docs. Keep unresolved fidelity work open. Revisit existing approximations when touching that system.

## Shared engine and presentation

- Build on the existing shared engine modules. Keep authored differences in overlay scripts or converted data. Fix shared assumptions at their source and test another consumer. Avoid room-ID exceptions, duplicate controllers and replay-specific logic.
- Render 256 × 192 on the top screen in 4:3. Preserve framing, fog, visibility, darkness, materials, animation and sound. Account for documented viewport adaptations when comparing images. Preserve the established dual-screen layout, touch navigation and keypad controls. Keep diagnostic displays off production builds.
- **Camera fidelity includes motion.** Trace road selection and switching volumes, event overrides, DMS tracks, eye and watch targets, projection, yaw, pitch, roll, tracking speed, cuts and return to automatic control. Check which controller owns each interval. Verify the converted data and the final view transform, including the up vector. Do not patch a missing tilt with a room-specific rotation.

## Local tools and inputs

For implementation and test runs, verify the tools and inputs you use. Documentation-only edits require document and Git checks. Recheck dependencies after environment changes.

Use dependencies installed or supplied by the owner. If one is missing or incompatible, tell the owner what to install and why, then wait for installation before running dependent steps. Do not download, extract, install or reuse agent-cached binaries or libraries without explicit permission. Continue independent work where possible.

1. Locate the repo root and identify the OS, shell, source tree, git status, compiler and tools. Check normal Downloads locations such as `%USERPROFILE%\\Downloads`, `$HOME/Downloads`, and, under WSL, `/mnt/c/Users/*/Downloads` as appropriate. Never hardcode a username.
2. Find the `.cue` and its referenced `.bin` tracks. Resolve each path from the CUE. Check file sizes, names, CUE references, and hashes **without modifying the originals**.
3. The upstream US 1.1 setup documents a **616,494,480-byte raw BIN** with SHA-1 **`34278d31d9b9b12b3b5db5e45bcbe548991ecbc7`** and expects `rom/image/SLUS-00707.bin`. Verify this before running that version-specific extraction. If the hash differs, determine the disc revision and appropriate supported configuration. **Never silently substitute versions or claim they match**. Stop only the incompatible extraction step if necessary and continue other independent port work.
4. Locate the melonDS executable in Downloads (including extracted folders) and inspect its version and supported command-line options. Use the installed version's actual interface. Check supported flags before use.
5. Verify melonDS is configured to run **DSi mode** with the owner's own required BIOS/firmware/NAND setup, and that any virtual SD or DSi homebrew boot configuration works. Do not source or download copyrighted BIOS/NAND files. If setup is missing, document the exact blocker and continue with builds/static tests.
6. Use the README build procedure and verify the generated package with `make -j4 sdcard`. Clean rebuild after SDK changes. Use a minimal TWL example to isolate toolchain failures when needed.

Keep a small local-only configuration for discovered tool paths, if needed. Do not commit absolute personal paths, ROM paths, emulator firmware paths, or local machine identifiers. The original BIN/CUE **must remain in Downloads**. Any local extraction or copy must be kept outside version control and removed when no longer needed.

## Protect game data and user files

- **Never add, commit, push, upload, archive for CI, or attach** the original `.bin`, `.cue`, `.iso`, PS1 BIOS/firmware, melonDS NAND, extracted original game assets, decoded textures/audio/video, or rebuilt disc images.
- Do not upload files merely because they were produced by an asset converter. Runtime assets derived from the disc are still game data. Never bypass licensing or security protections to obtain game data or firmware.
- Prefer generating assets locally from the user's disc during development or with a documented user-side extraction script. Only original port source code, tools, build definitions, docs, and legally appropriate small test data belong in the repository.
- Create or update `.gitignore` **before** extraction or building. Cover at least: ROM/disc images, extracted/converted game content, emulator/NAND/firmware files, `build/`, `dist/`, caches, generated `.nds`/`.elf`/`.map` binaries, logs, temporary images, and personal local config. Keep exclusions targeted enough not to hide important source files.
- **Before every commit and push**, review `git status --short` and `git diff --cached --name-only`. Inspect staged file sizes/types. Refuse to commit any suspect copyrighted or generated content, even if the filename differs from the usual extensions.
- Never use `git add -A` or `git add .` indiscriminately. Explicitly stage the intended source and documentation paths.
- Never modify or delete the owner's original Downloads files. No use of force-push, destructive reset, or removal of unrelated untracked files.

## Implementation and verification

- **Avoid runtime floating-point math on the DSi.** Neither ARM9 nor ARM7 has a hardware FPU. Use integer or fixed-point arithmetic and preserve the original scales, rounding and overflow behavior. Watch for implicit conversions and math library calls that introduce software floating point. Host tools may use floating point when the converted results match the original values and precision.
- Prefer small C modules and deterministic host converters. Use native hardware adapters. Avoid broad frameworks, busy waits, costly per-frame allocation and redundant work. Keep simulation, rendering and streaming independent. Optimize data layout, visibility and caching before reducing visual quality. Preserve simulation speed and event order under load.
- For a regression, reproduce the reported case first. Compare at the same input, difficulty, state and time. Find the earliest divergence, correct its cause and rerun the case plus a nearby unaffected one. Expected results should come from PS1 evidence. A fixture that repeats the port’s own values only checks for change.
- Build after meaningful implementation changes. When asset layouts change, update the converter, loader and manifest version together, regenerate locally and verify the package. Test focused host fixtures and the actual affected scene in melonDS DSi mode. Use `/proc/<pid>/mem`, savestate checkpoints and `--quiet` for `diagnostics/school_replay.py`. Recreate checkpoints when code or data changes invalidate them.
- Run melonDS in a visible window on the owner's desktop for game tests, diagnostics and automated replays so the owner can spot issues as they happen. Keep the window visible during playback. If the desktop is unavailable, report that before using a virtual display.
- Validate systems in real gameplay as well as isolated fixtures. Use focused checks during development and reserve full-route replays for acceptance. Verify state continuity across checkpoints, including gear, event flags, enemy defeats and save restoration.
- Report build success, host checks, emulator results, PS1 comparisons and physical DSi/DSpico observations separately. A playable route can still have incorrect timing, camera, AI or audio. Keep those gaps visible even when progression passes. If a test is blocked, document the missing prerequisite and continue independent checks.
- Compare representative gameplay frame intervals with a measured NTSC-U baseline. Never assume fixed 30 or 60 FPS or use emulator speed as game FPS. Record configuration, scene, timing distribution and load stalls. Measure peak RAM and fragmentation, texture and palette margins, polygon and vertex counts, audio contention, SD latency and median and worst frame intervals.
- Profile representative worst cases with interacting systems enabled together. Keep instrumentation on the diagnostics branch. Confirm performance on physical hardware before making hardware claims.

## Branches, commits and cleanup

- Treat `master` as the **clean production branch**. Commit small, tested, meaningful source changes there. Keep it buildable whenever feasible.
- Put one-off experiments, harnesses, tracing, stress tests, diagnostic screens and test-only code in a **separate `diagnostics/dsi` branch**, ideally using a Git worktree outside the main checkout. Keep diagnostic experiments off `master`.
- If a diagnostic experiment proves useful, apply or cherry-pick **only the production-quality change** into `master`. Do not merge all the tests and debug scaffolding. Keep permanent production validation tiny and purposeful.
- Commit each tested logical change with a short, one-sentence present-tense message. Keep coupled schema and runtime changes playable together.
- Do not commit broken experiments, autogenerated build products or broad unrelated formatting changes to `master`. Do not rewrite existing history or overwrite unrelated user changes.
- When the owner authorizes pushing, push tested `master` commits incrementally to the verified owner-controlled `origin`. Before each push, repeat the staging checks and inspect the outgoing commits, paths, sizes and file types. Verify the remote revision afterward. Keep `diagnostics/dsi` local unless explicitly asked to push it.
- Clean up stale agent-created temporary outputs when no test uses them. Preserve user files, original media, firmware, tools, active caches and worktrees.

## Documentation and handoff

- Keep `docs/PORT_STATUS.md` and each active plan under roughly 150 lines. Preserve current evidence, open discrepancies, blockers and the next three actionable tasks. Check off only the behavior actually verified. Distinguish progression from fidelity.
- Periodically append older results and status history to `docs/VERIFICATION_ARCHIVE.md` before trimming the active files. Do not read the archive during routine work. Use append-only writes and verify the new material separately. Include intended archive updates in the documentation commit. Preserve unrelated edits.
- Report the changes and commits, what passed, what remains unverified, measured performance if available, known PS1 differences and the next concrete task. Never invent assets, results, upstream APIs or compatibility. Respect pauses and milestone stop points.
