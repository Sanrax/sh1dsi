# SH1DSi — Compact Engine & Gameplay Completion Plan

**Baseline:** `master` (`0fa4a58`), `diagnostics/dsi` (`c7bb354`)
**Reference:** Pinned PS1 decomp + USA 1.1 disc.
**Goal:** Finish and generalize all shared engine, graphics, audio, combat, UI, and lifecycle systems before expanding the campaign beyond Orridge Bridge.

## Ground Rules

- Nintendo DSi only; keep native 256×192 3D top screen and original PS1 frame pacing.
- Reuse existing modules (`camera.c`, `enemy.c`, `firearm.c`, `combat.c`, `audio.c`, `lighting.c`, `field_event.c`, `paper_map.c`, `game_state.c`, `movie.c`). Do not rewrite working systems.
- Prefer extracted PS1 data over hardcoded room/area branches. Do not expand playable campaign past Orridge Bridge (later-area assets allowed only in isolated test fixtures).
- Obsolete dev saves may be dropped cleanly. Keep diagnostics/fixtures on `diagnostics/dsi`.
- Use focused host/melonDS subsystem tests — **no** repeated full-route replays. Make small, 1-sentence commits.
- **Token hygiene:** Archive old verification logs from `docs/PORT_STATUS.md` and `docs/sh1dsi_implementation_plan.md` into `docs/VERIFICATION_ARCHIVE.md` (keep active docs <150 lines). Run `school_replay.py` with `/proc/<pid>/mem`, savestate checkpoints, and `--quiet` output.

## Already Implemented (Do Not Redo)

- Shared PS1 `VC_ROAD_DATA` camera (`camera.c`), movement (`speed_zones.c`, run/sidestep/quick-turn/tank), and IPD wall heights (`collision.c`).
- Multi-species enemy vtable (`enemy.c`, `enemy_stalker.c`), Bank B 3-slot VRAM partitioning (`vram_layout.c`), and persistent `enemyAlive[45]` masks.
- Handgun + Shotgun (`firearm.c`), `combat.c` sweep/hit queries, healing items (`Health Drink`, `First Aid Kit`, `Ampoule` + `healthSaturation`), grab escape, and `fieldEventAbandon()` on Game Over.
- Owned-buffer audio (`audio.c`, `audio_spatial.c`), `SHGS` v5 save recovery (`checkpoint.c`), FMV playback (`movie.c`), and basic paper map (`paper_map.c`) / text inventory (`inventory_ui.c`).

---

## 1. Generalize Map, Streaming & Events
- [x] **Namespaces & descriptors:** Replace `SchoolRoom` / school-specific enums with full-game map/room descriptors owning overlay ID, asset path, environment, audio, encounters, and events.
- [x] **Sector streaming:** Replace `roomIsOldTown()`, `roomUsesSector()`, and `streetFile = next == SchoolStreet` (`room.h:42-50`, `main.c`) with a generic streamed-map flag + sector asset path so Central Silent Hill and Resort Area share the exact same pipeline.
- [x] **Dynamic objects & triggers:** Generalize interactive props (moving platforms, switches, animated doors, puzzle objects) and move remaining `useRoomItem()` / room-feature switches out of `main.c` into descriptor-driven `field_event.c` dispatch.

## 2. Complete Player, Health & Weapons
- [x] **Movement & health gaps:** Add backward evasive step, weapon-ready movement, options-driven control modes, difficulty-scaled damage audit, knockdowns/invulnerability/stagger polish, and status condition output for the UI.
- [x] **Shared weapon layer:** Wrap `firearm.c` and a new melee controller under a unified weapon interface (equip/unequip, upper/lower pose blending, movement locks, attack timing, ammo/reload, VFX/SFX, persistent state).
- [x] Add Hyper Blaster, Hunting Rifle, Knife, Steel Pipe, Emergency Hammer, Axe and Katana with original PS1 parameters and shared `combat.c` melee sweeps.
- [ ] Finish the weapon roster with Chainsaw and Rock Drill using the same PS1 references and shared combat paths.
- [x] **Combat completeness:** Add finishing kicks/stomps, downed-enemy recovery, configurable auto-aim/weapon-ready, and shooting/fighting kill counters for results/rankings.

## 3. Complete Enemy AI & Collision
- [x] **Safety & lifecycle:** Add `NULL` guards for `grabFromBehind`/`grabFacing` (`enemy.c:224-232`); audit optional callbacks, deactivation/respawn rules, slot limits, and enemy-to-enemy collision.
- [ ] **Representative species validation:** Implement at least one quadruped (Groaner), one flyer (Air Screamer), and one small ground enemy (Creeper) in isolated fixtures to verify vertical/flying movement, detection (proximity/flashlight/sound), and hit queries alongside Grey Child and Split Head.
- [x] **Collision gaps:** Verify multi-elevation/overlapping floors, ledges, dynamic object collision, sector-boundary collision, and vertical flying hit queries.
- [x] **Radio hook:** Expose nearest active enemy distance query for Pocket Radio static.

## 4. Data-Driven Graphics, Lighting & Atmosphere
- [x] **Unified `RoomEnvironment`:** Replace hardcoded `lightingFog()`, `lightingEntranceFog()`, and `lightingStreetFog()` (`lighting.c`, `room.c:1239`) and Split Head's hardcoded arena light with per-overlay/room presets extracted from PS1 `WorldEnv` (backdrop/clear color, fog color/shift/offset/curve, ambient RGB, flashlight tint/attenuation, fog-with-flashlight behavior, event-driven light overrides).
- [x] **Actor lighting:** Upgrade `lightingActorColor()` (`lighting.c:160`) for position/flashlight-distance/facing modulation (or synced DSi directional light) so actors emerge naturally from darkness.
- [x] **Bounded particle system:** Add a reusable fixed-pool particle system for outdoor snowfall/ash, blood (respecting Blood Color option), fire/smoke, dust, and muzzle flashes/impacts.
- [x] **Rendering audit:** Verify PS1-style transparency/blending, animated textures, actor shadows, independent object transforms, and screen fades/flashes without altering original aesthetics.

## 5. Audio Banks, BGM & Pocket Radio
- [x] **Area-scoped PCM:** Replace permanent static buffers (`main.c:59` 612 KiB `samples[]`, `drawbridge.c:36` 64 KiB, `statue.c:19` 40 KiB) with a compact resident core bank (footsteps, UI, gunshots, common doors) + overlay-scoped banks loaded/released on map transitions via `audioReadBank()`.
- [x] **Playback & BGM:** Add channel priority/contention, looping environmental sources, and streamed/buffered BGM & ambience driven by room/event descriptors (with fades, independent BGM/SE volume, and stereo/mono).
- [x] **Pocket Radio:** Add `ItemPocketRadio` (inventory on/off) with enemy-proximity static that yields cleanly to dialogue/priority SFX and preserves original enemy-detection rules.

## 6. SH1-Themed Graphical Bottom-Screen Inventory & Map Integration (Start Now)
- [x] **Visual theme:** Strictly match Silent Hill 1's Select/Pause Screen aesthetic on the DSi 2D sub-engine (256×192): black background, SH1 cyan-blue gradient header/footer bars, serif typography, and original/pre-rendered item art. Do not use dual 3D engines.
- [x] **Layout (reference mockup):**
  - Top row (`Status` | `Equipment` | `Command`): Harry portrait with SH1 color-coded health status indicator (no generic modern health bar by default); equipped weapon icon + name and magazine/reserve ammo; context-sensitive command list (`Use`, `Look`, `Equip`/`Unequip`, `Reload`, `On`/`Off`) showing only valid actions.
  - Middle row: horizontally scrollable/paginated item tile strip with quantity badges and highlight frame.
  - Lower panel: item index (`No. X`), `Name`, and description.
  - Bottom bar: `Option` | `Exit` | `Map`.
- [x] **Dual-screen swap:** Support instant switching on the bottom screen between **Status/Inventory** and the **active Map** (via the bottom `Map` bar button or physical shortcut), with both touchscreen and D-pad/button navigation, proper simulation pause behavior, and zero input leakage to gameplay.
- [x] **Inventory data:** Complete the PS1 `ItemId` namespace, metadata, ordering, and individual contextual puzzle-item use rules (no SH2+ item combining).

## 7. Generalized Map System
- [x] **Descriptor-driven maps:** Replace school/Old Town assumptions in `paper_map.c` with per-area map descriptors (multi-floor buildings + outdoor areas, generalized world-to-map projection, collectible availability rules).
- [x] **Annotations:** Add persistent PS1 map markings (visited areas, open/locked/broken doors, directional arrows, POIs, progression marks) saved in `GameState`.
- [x] **Controls:** Support touch panning, zooming, floor switching, and paused-map vs. optional live-map behavior without revealing unexplored info.

## 8. Original Options & Extra Options
Implement a persistent settings store (independent of campaign saves, applied immediately, resettable to PS1 defaults) shared by Title and In-Game menus:
- [x] **Standard Options:** Brightness Level, Controller Config (DSi-adapted presets for fewer shoulder buttons + optional touch shortcuts), Screen Position (where meaningful), Auto Load, Sound (Stereo/Mono), BGM Volume, SE Volume. Omit/disable Vibration on unsupported DSi hardware.
- [x] **Extra Options (hidden menu):** Weapon Control (Press/Switch), Blood Color (Normal/Green/Violet/Black), View Control (Normal/Reverse), Retreat Turn (Normal/Reverse), Walk/Run Control (Normal/Reverse), Auto Aiming (On/Off), View Mode (Normal/Self View), Bullet Adjust (×1–×6). Verify completion-locked Self View & Bullet Adjust via test fixtures.

## 9. Game Lifecycle, Save UI & Completion State
- [x] **State controller:** Add Title Screen, New Game, Difficulty (Easy/Normal/Hard), Continue, Load Game, Options, pause via Status/Inventory and Map, Cinematics, Game Over, and Return to Title (retaining a dev quick-entry hook).
- [x] **Save/load:** Add SH1-themed DSi save-slot UI and extend `GameState` with flashlight/radio state, map annotations, elapsed time, kill stats, and completion/Next Fear/unlockable records.
- [x] **Cinematics:** Generalize actor/camera sequencing, timed dialogue, fades, and skip-to-final-state cleanup alongside existing `movie.c` FMV playback.

## 10. Budgets, Focused Tests & Stop Gate
- [ ] **Budgets:** Measure and bound peak Main RAM, VRAM/palettes, geometry/vertices, PCM/streaming buffers, audio channels, SD transition latency, and frame pacing (flagging any tests requiring physical DSi hardware).
- [ ] **Focused verification:** Run targeted host/melonDS fixtures for streaming, mixed species, all weapon categories, damage/healing, graphical inventory + map swap, `WorldEnv` lighting/fog, particles, audio contention, Pocket Radio, map annotations, Options/Extra Options, save/settings persistence, and cinematic skipping.
- [ ] **Stop gate:** Once all systems above pass and one segmented regression check confirms existing Midwich-to-Orridge content works, **stop and report engine readiness** (completed systems, measured budgets, remaining hardware checks). Do not start campaign expansion until approved.
