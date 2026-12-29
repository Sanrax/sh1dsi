# SH1DSi — Engine Scalability Plan

**Prerequisite:** Engine consolidation plan. **Goal:** Remove legacy room-specific engine coupling incrementally so existing shared systems can support more data without accumulating special cases.

## Ground rules

- Follow AGENTS.md. Preserve existing behavior and resource budgets. Do not rewrite working algorithms, introduce a scripting VM or expand campaign scope within this task.
- Migrate one representative consumer at a time; verify it and another unaffected consumer. Keep converter, loader and manifest changes atomic.
- Verify locally with host tests and melonDS DSi mode. Prefer small C modules, bounded overlay-local data and explicit resource ownership. Do not replace efficient fixed-size buffers solely for stylistic reasons.

## 1. Room asset and resource architecture

**Why:** loadRoom() and the converter branch on legacy room IDs and format magics for textures, geometry, collision and embedded resources.

- [x] Define one versioned, bounded section-based room format for geometry, collision, resource references and prop metadata; retain flat/indexed/streamed storage where useful.
- [x] Make loading/validation section-driven rather than room-ID-driven. Preserve VRAM allocation rules, streamed block bounds and the existing hardware rendering path.
- [x] Migrate existing legacy formats gradually. Remove superseded branches only after the migrated consumers pass focused checks.
- [x] Share schema constants and validate counts, offsets, resource requirements and converter/runtime compatibility.

**Done when:** Ordinary rooms use the same loader and format; room-specific resources are declared in data or their owning modules.

## 2. Pickups, props and overlay tables

**Why:** Legacy static pickup arrays, global batch IDs and small global tables make ordinary content additions require engine changes.

- [x] Standardize on the existing data-driven pickup path; migrate legacy pickups without changing their current behavior or reward semantics.
- [x] Use local prop IDs and reusable behavior/visibility descriptors. Keep genuinely specialized behavior in its owning module, not a global renderer switch.
- [x] Review manifest (256), interaction (32), visit (48), transition (256), pickup (8) and tile (4) limits. Move growing data tables to bounded overlay-local loading where appropriate.
- [x] Retain measured hardware caps; share capacity checks between host conversion and runtime, and reject unsupported sizes clearly.

**Done when:** Adding ordinary data records requires no new renderer/loader branches; memory use remains bounded.

## 3. Event and camera ownership

**Why:** Event dispatch and camera pose/projection selection currently consult overlapping module-specific conditions.

- [x] Use explicit active-event ownership and consistent start/update/finish/cancel semantics over the existing callback system.
- [x] Keep authored conditions local to their owning handlers. Centralize modal input, pause and camera ownership rules.
- [x] Consolidate camera ownership, pose, projection and handoff around cameraOrientedView() and cameraTrackRoadAim(); retain the new shared rotation math and cinematic prepare() interface. The renderer consumes the resolved description.
- [x] Verify normal, modal, skipped, interrupted and resumed paths; check preparation termination and avoid unnecessary redraws.

## 4. Focused module separation

- [x] Extract room decoding and transition handling from room rendering where it removes proven coupling.
- [x] Separate session/field orchestration from main.c and player movement/animation/combat responsibilities only where necessary for the above changes.
- [x] Keep public interfaces small; avoid churn caused solely by file length or naming.

## Acceptance gate

- [x] Build and validate assets; run focused regression checks after each migration. No new room-ID branches for generic behavior.
- [x] Compare memory/VRAM budgets and timing against the pre-change baseline; report regressions and consciously retained exceptions.
- [x] Update PORT_STATUS.md and stop at the existing Act 1 scope boundary; do not begin unrelated content work.
