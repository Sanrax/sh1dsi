# SH1DSi — Act 1 Completion Plan (Intro to Orridge Bridge)

**Resumed from `master` at `e49b24b`** **Reference:** Pinned PS1 decomp + USA 1.1 disc. **Goal:** Complete the continuous Act 1 campaign from New Game (opening crash → Alley Nightmare → Cafe 5to2 → Old Town → full Midwich Elementary → Orridge Bridge), using real encounters to finish enemy validation and measure real-world DSi budgets before expanding into Central Silent Hill and Alchemilla Hospital.

## Ground Rules & Token Hygiene

* Target Nintendo DSi only; preserve native 256×192 rendering and original PS1 frame pacing.
* Build strictly on existing shared systems (`room_catalog.c`, `field_door.c`, `field_event.c`, `cinematic.c`, `enemy.c`, `weapon.c`, `environment.c`, `particles.c`, `music.c`, `radio.c`, `inventory_ui.c`). Flag and fix any leftover shared-engine coupling exposed while adding rooms.
* Preserve the normal New Game start and separate L shortcut. Only an unseeded route counts toward continuous progression.
* Use focused host/melonDS fixtures per milestone; do **not** run repeated full-route replays. Use `/proc/<pid>/mem`, savestate checkpoints, and `--quiet` in `diagnostics/school_replay.py`.
* Keep `docs/PORT_STATUS.md` and active plans under \~150 lines by periodically offloading older verification notes to `docs/VERIFICATION_ARCHIVE.md` (do not read the archive during routine work). Make small, 1-sentence commits.

## 1. Opening Sequence, Alley Nightmare & Cafe 5to2

* [x] **Opening & Cheryl chase:** Wire New Game into the opening crash/awakening and Old Town approach to the alley using existing `movie.c`, `cinematic.c`, `environment.c`, and sector streaming.
* [x] **Alley Nightmare:** Implement the alley transition, darkness/lighting shift, Grey Child ambush, and wake-up transition into Cafe 5to2.
* [x] Check the reported title alignment, small text, caption rollout, borders, fog, gate controls, rain, insect groups and Cafe poster in focused host and melonDS tests. See [port status](PORT_STATUS.md) for the measurements and remaining differences.
* [x] Reproduce the street collision stop and missing camera tilt. Test the intersection, scripted takeovers, match controls and wheelchair view against USA 1.1. Compare the fence approach and reveal in melonDS.
* [ ] Retest the stepped cinematic border, audio, diagonal run and west approach on DSpico with regenerated assets. Check matched-input movement timing, camera handoff, enemy activation and the fence geometry swap before signing off on fidelity.
* [x] **Cafe 5to2 progression** — The New Game replay verified Cybil’s handgun, flashlight, kitchen knife, Old Town map, first Air Screamer fight, Pocket Radio and cold Continue. Check flight and dialogue timing and restore window debris separately.

**Done when:** New Game plays continuously from the opening through Cafe 5to2, Harry acquires his starting gear authentically, and the Air Screamer validates flying movement, 3D vertical hit queries, and `EnemySpecies` in real play.

## 2. Pre-School Old Town & Mixed Street Encounters

* [x] Match the shared entry and moving spawn ranges in Game_NpcRoomInitSpawn. Test the Q12 boundaries, scripted release and re-entry with a saved defeat mask.
* [x] Separate the overlay's 32 spawn records from active actors. Verify selection across three MAP2_S00 tables, all difficulties and two defeat masks using stationary test actors.
* [x] Connect the Cafe to Old Town through the radio gate and first-exit scene. From the earned notebook, verify the scripted camera, map zoom, ordered marks, normal and shortened playback, both Start skips and re-entry. The unbroken New Game acceptance run remains open.
* [x] Validate the shared loader against 158 Old Town candidates and exercise dense junctions, packed textures and null model links in melonDS. The screen measures capacity and leaves reachability open.
* [x] From the earned Cafe notebook, traverse Old Town and both alley gates in melonDS. Decline and then take the Steel Pipe. Host fixtures check shared floor pickups and the four alley door ends.
* [x] Read the school note and the two sketchbook pages. Check both voices, the Midwich circle, normal playback, both Start skips and inventory Look from the earned Cafe save.
* [x] From the Cafe notebook, approach the doghouse before and after collecting the clue. Check decline, retry, the exchange for the House Key and the empty doghouse in melonDS.
* [x] Replay the return from the school drawing to Levin from the earned Cafe save. Check the missing pavement at the 84/83 seam, validate all 158 candidates and inject sector read faults on host. See [port status](PORT_STATUS.md) for results.
* [ ] Retest the reported `f4cd111` post-alley freeze and transient roof stretch on DSpico with matching ROM and regenerated assets. The melonDS run did not reproduce the freeze.
* [x] From the earned Cafe notebook, unlock the Levin Street house, copy and reread the wall map, take all four supplies, save and cold Continue. Check exit and re-entry.
* [x] Check the locked response and House key caption against USA text and colors. Audit the six model priorities across packed scenes and repeat the Cafe mat and Levin wall camera sweeps in melonDS. Check physical occlusion on DSpico separately.
* [x] From the earned Levin notebook, collect Woodman, Lion and Scarecrow with declines and retries, return to the notebook and cold Continue. Check mark timing against USA 1.1.
* [x] Unlock the Door of Eclipse from Action and Status. Verify remaining lock counts, key consumption and re-entry after interruption.
* [x] Enter the Levin yard, play the eclipse, take both drinks and cold Continue. Check normal re-entry without repeating the scene.
* [x] Check the yard gate in both directions and reach the Midwich front steps across the night streets from the earned post-eclipse save.
* [x] Verify both entrance doors, the early exit reminder and entry to the south hall.
* [x] Test both encounter switches in each house on the host, compare the post-boss override with USA 1.1 and cold Continue after changing sides in Levin. Repeat the Gordon crossing in both directions before and after the church in seeded melonDS tests.
* [x] Check grouped spawn selection on the host and compare Groaner animation and collision tracks with the pinned code. Verify the 23-bone model on the host.
* [x] Compare Groaner state changes and detection to the pinned routines in controlled host cases. Recheck the shared weapon changes from New Game through the Cafe fight in melonDS.
* [x] Enable Groaners through the shared encounter loader. Check two live actors, bite, handgun kill and west mask in melonDS from the earned Levin notebook. Check defeated slots on re-entry on the host.
* [x] Compare outdoor Air Screamer animation, detection, steering, flight, control transitions and damage reactions with pinned routines on the host. Check street ceiling queries separately.
* [ ] Verify continuity from New Game with live encounters during the segmented acceptance pass.
* [x] Enable both species under `EnemySpecies`. Check a mixed attack in melonDS and a daylight crossing with both Bank B models, full Bank D scenery and the previously validated third slot reserved.
* [x] In seeded melonDS tests verify a handgun kill, delayed East mask, distance unload and return through the spawn ring. Check a Hard summon and test repeated summons to capacity on the host.
* [x] Match ground blood scatter against the pinned routine. Check Groaner and Air Screamer deaths in daylight melonDS fixtures. See the status for DS blending and texture limits.
* [x] Compare targeting and first shots in two stationary USA encounters and repeat the earned night fight against both species in melonDS. One approach survived. See [port status](PORT_STATUS.md) for attack timing differences and the second approach.
* [ ] Recheck attack cadence, lock release and survival under moving encounters during acceptance.
* [x] **Radio outdoor range guard** — The encounter fixture verifies the 32 m cutoff. Squared distances are below 1024 before the 8-bit shift.

**Done when:** Harry can traverse from Cafe 5to2 to Midwich Elementary through the original key hunt with live mixed Air Screamer/Groaner encounters, snowfall, fog, layered music, and Pocket Radio static.

## 3. Worst-Case DSi Budget & Stress Gate (Replaces Synthetic Section 10 Check)

Reuse the [engine validation results](Old%20Docs/sh1dsi-engine-validation-plan.md#segmented-checks-and-budgets) for the opening, school, Split Head and bridge checks. Profile the mixed street when both species are present. The piano shortcut and isolated starts leave the connected regression open.

* [x] Run a diagnostic street crossing under fog and snow with layered music, both radio voices and three full enemy texture slots. Record heap, geometry, draw intervals and streaming latency separately from the live enemy gate.
* [x] Measure a live Hard encounter and a successful mixed daylight swap. Record separate earned night checks. The forced music stress run exposed radio preemption and dropped effects.
* [x] Bound channel contention and repeat the live street checks with forced layers. The paired daylight and earned night runs retained radio and effects. During sustained combat, 28 music voices yielded and two starts waited. Reuse the Split Head measurements for the arena.
  * Peak Main RAM & heap fragmentation (music bank + field audio + weapon + enemies + sector buffer)
  * VRAM/palette margins (Banks B/C/D/E/F) and geometry/vertex counts
  * Audio channel contention and SD sector-swap latency
  * Median and maximum render intervals in melonDS
* [ ] Compare real DSi and DSpico timing with USA gameplay. Check physical SD stalls, movie playback and the live audio mix under pressure. The owner confirmed the Power restart.

**Done when:** Budgets are measured, documented concisely in `docs/PORT_STATUS.md`, and any RAM/VRAM/channel spikes are bounded before populating more areas.

## 4. Populate Remaining Midwich & Otherworld School Interiors

* [x] Load the 61 Grey Child records and per-floor collision tracks. Compare difficulty and event callbacks and patrol logic with USA 1.1. In melonDS check all four overlays, a shotgun kill and both courtyard medallions from isolated starts.
* [x] Add Creepers under `EnemySpecies`. Compare both floor tables, controls and collision transitions with USA 1.1. Check the five-actor limit, both foot reactions, mixed spawns, a shotgun defeat and a separately seeded defeat bit in melonDS.
* [ ] Add Larval Stalkers. Verify Creeper group calls, Grey Child pursuit, attack timing, defeated slots on cold load and live school budgets on the linked route.
* [ ] **Pickups & interactive props:** Populate missing supplies, ammo, notes, and interactive props/inspections in the already-converted school interiors (`PORT_STATUS.md` notes geometry, collision, and camera roads already exist) using `pickup.c`, `room_prop.c`, `field_door.c`, and `field_event.c`.
* [ ] **Map marks & progression:** Verify Midwich/Otherworld paper-map acquisition, door/room marks, and notebook cold loads across the full school route.

**Done when:** Midwich and Otherworld Midwich have their complete authored enemies, pickups, and interactions without adding room-specific hacks to shared engine code.

## 5. Optional Polish & Act 1 Acceptance Gate

* [x] Add **Chainsaw** and **Rock Drill** profiles to finish the Next Fear weapon roster.
* [x] Replay New Game through the Cafe notebook and cold Continue on the resumed engine, including manifest 80. Verify inventory, magazine, health, story flags, radio and defeat state through paired checkpoints.
* [x] On the separate piano route, check both infirmary notebook loads and carry the supplies through the Chemical, gold medallion, courtyard encounter, boiler and tower into Otherworld Midwich.
* [x] Check Otherworld intro playback and skip from the same checkpoint. Exercise the arena intro, shotgun, phone and drawbridge separately in melonDS.
* [x] Defeat Split Head from an isolated arena start. Check the victory, movie and both boiler dialogue paths through return of control. Compare flag order with USA 1.1 and verify Continue with earlier post-boss notebooks. Linked traversal and timing parity remain open.
* [x] Match the seeded USA arena fire ramp, phase update and early skip distinction in host tests. Verify both light states, the fight and return of control in melonDS. Random sequence and displayed frame parity remain open.
* [x] Carry the isolated victory through Gordon’s key, the church-bell scene and the restored school’s west exit. Check event, latch and gear state across snapshots.
* [x] Extend the seeded arena checkpoints from the west exit through Gordon’s house, church, altar items and the Orridge control room. Verify both key uses and road 94 after lowering. Check town flags in three post-boss fixtures and two earned saves from the Cafe and infirmary.
* [x] Reproduce the church vertex overflow and verify ordered sector strips against decoded geometry, 158 capacity candidates and full dialogue playback. Recheck with live enemies during acceptance.
* [ ] **One segmented Act 1 regression pass:** Run checkpointed `.ml8`/`.sav` segments from New Game → Cafe 5to2 → Old Town → Midwich → Split Head → Restored School → Gordon House → Balkan Church → Orridge Bridge.
* [ ] **Stop gate:** Report Act 1 readiness (completed milestones, measured budgets, and physical hardware checks needed) and wait for approval before expanding past Orridge Bridge into Central Silent Hill and Alchemilla Hospital.
