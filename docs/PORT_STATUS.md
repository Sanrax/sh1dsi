# Port status

## Playable route

- New Game follows Cheryl through both gates, the nightmare ambush and the Cafe 5to2 movie. Harry wakes with empty pockets and receives a loaded handgun from Cybil. The remaining Cafe events and the route to school are unfinished. Hold L when confirming difficulty to jump to the Midwich piano. That separate route reaches Orridge Bridge. It covers both medallions, the boiler and tower, the Otherworld school puzzles, Split Head, restored Midwich, Gordon's house, Balkan Church and the drawbridge.
- Version 9 notebooks store maps and marks, item switches and quantities, player and equipment state, story flags, enemy masks, elapsed time, kill totals and Next Fear records. Versions 3–8 are obsolete. Completion is tested with synthetic entries only. Status shows a health scan, equipment, a centered item strip, stock and contextual commands.
- Gameplay and scripted cameras fill 256 × 192, showing more above and below the original view. In-game movies use a centered crop. The letterboxed title film preserves the opening text. Rooms share the PS1 camera road evaluator. The engine has shared combat, enemy slots, door and puzzle dispatch, moving props and a sector loader.
- Generate assets locally from the verified USA 1.1 disc. The current package uses manifest version 65. Regenerate older packages locally.

## Boot and title

- Cold boot shows the USA warning, Konami and KCET, followed by the 2,067-frame C1 film. A or a tap skips directly to the title. Auto Load can resume a notebook after the logos. The touch screen shows the skip prompt, then blue menu selections and the build commit.
- SMV3 streams stereo PCM with a 322,560-byte ring and 16 frames of read-ahead. Host checks matched decoded audio for C1, Alessa and the church and covered truncation, delayed frames and both skip policies. The full intro reached the title and New Game in melonDS 1.1 DSi mode on virtual DLDI. Physical SD throughput and audio sync remain unverified.
- After early movie failures on DSpico, the reader now stages aligned 8 KiB reads, retries failed packets twice and reports persistent faults before continuing. All five films passed host checks. Injected bad sizes at intro frame 50 and crash frame 70 still led to the title and street in melonDS. The owner confirmed working movies, ambience, music and voices on DSi with DSpico.

## Opening

- The 345-frame M1 crash leads into OPEN.DMS. The shared scene player follows 73 camera keys, the actor track and five silent subtitle cues. In melonDS, START and uninterrupted playback both ended at Q12 (-24864, 626512) on camera road 26. Movement, 300 snowflakes and empty inventory were checked. The largest opening sector reads 501,544 bytes. The first sector includes scenery across the eastern edge for the camera pan.
- Reproduced corrupt frames during sector changes in melonDS. The renderer now holds the previous frame while replacing textures. A 60 Hz screen capture of the south-to-west run showed no corrupt frames. Each of the two new sectors finished reading before activation, with over 20 m to the previous boundary. Check residual side-street pop-in and swap pauses on DSpico.
- The five awakening messages have no voice in the map script. The MAP000 ambience loop starts after the crash. The isolated melonDS audio stream contained nonzero samples during M1 and the awakening. The three street regions and the car trigger lead to the 119-frame M2 movie. All four approaches passed a host waypoint replay. The middle route in melonDS ended at (-17.5, 129.5) and activated the first score layer at event 3. Path timing and footstep pitch are approximate. The school shortcut passed the infirmary notebook replay and cold load.
- Cheryl uses a 380-vertex rig, a 16 KiB skin and ten palettes in the first free actor slot. The 973-tick scene includes the three USA XA lines and returns to the road camera at tick 603. Host and melonDS checks covered the captions and voice cues. The DSi replay returned control at (-29, 125) facing southwest. Camera and waypoint timing need a PS1 comparison.
- Running past Cheryl previously stopped with “Invalid sector data.” in melonDS on two approaches. The alley sector needs 283 collision edges. Both approaches loaded it with the 288-edge buffer (+384 bytes). The host replay now decodes collision in all 32 streamed sectors. Retest the chase on DSpico.
- Four wrong-way triggers play the original reminder and turn Harry back. The host replay covered re-entry, all three alley approaches and 28 map discovery triggers. In melonDS the east exit returned Harry one metre west and restored control.
- Cheryl runs through the street, reappears in the alley and turns at the gate. Host checks cover all three entrances, both silent camera sequences and the spatial gate sound. The west and diagonal routes reached the gate in melonDS. The camera cuts, horizontal visibility test, turns and animation timing approximate the PS1.
- The first gate uses sound pair 4 and loads the alley at (-96.4, 247). In melonDS the return action showed the reminder. A checkpoint replay reached the second gate on camera road 64. All 2,841 textured and flat faces survived repacking the first alley from eight pages (240 KiB) to seven (208 KiB). The 21 school street sectors still convert identically.
- The alley now blends toward preset 6 along six disc waypoints. The second gate reaches 50% darkness. Both ambient loops use their own repeat positions. The host fixture verified concurrent playback, cleanup and forward lighting interpolation. In melonDS the sky and walls darkened through the turns to the second gate. Check the audio mix and brightness on hardware.

- The second gate leads to the nightmare. Returning opens the dead end. A melonDS checkpoint replay verified the match scene, both subtitles, darkness and the warm light on the walls. Backtracking preserved the light and triggered message 26. The gesture uses 21 map animation frames. Cue timing needs PS1 comparison. Harry raises his right arm while walking. The flame follows the hand using the last free tile in the 32 KiB particle atlas and at most eight vertices. Its alpha blending and open hand approximate the original.

- The host replay covers 40 inspection edges, including rotated objects and the car. A melonDS replay walked from the match scene to the corpse on road 71. The score mask advanced from 3 to 63 through all four alley triggers. The wheelchair inspection showed the original text. The tilted wheel turned and its audio channel started within eight metres. Check the positional mix on hardware.

- The corpse scene uses two original XA lines resolved through the USA sound table. The host fixture checked the 390-tick sequence and cancellation. In melonDS both captions appeared in the first-person view. The road camera resumed at (-251.12, 218.56) on road 71 with music mask 127. The approach and camera timing are approximate. THRF908 replaces the wheelchair block after the close-up. A host collision trace verified the return path closes at the fence.

- A production melonDS replay reached Cafe 5to2 from New Game. All three Grey Children activate together after the close-up. The encounter uses the opening damage multiplier, attack mix, map animations and sound bank. Pursuit around corners approximates the PS1 and lacks the off-camera instant turn. The scripted defeat restores 100 HP and loads Cafe point 4 on road 74. Host and focused emulator checks covered the 257-frame M3 movie. The production run skipped it and saved a checkpoint with no items. Check both paths on DSpico.

- The Cafe conversation plays 44 captions and 43 XA clips over 8,835 ticks. The two speech buffers use 1,524,096 bytes. The production replay reached a checkpoint with one handgun and 15 rounds after skipping. Full playback in a focused replay gave the same result. The music gain fell from 4096 to 2506 and then zero after Cybil left. The seated animation uses the DMS height so booth collision cannot lift Harry above the table. Check voice sync, the stand cue and the handoff on DSpico. The approach and handoff timing still need a PS1 comparison.
- A cold Cafe restore selected the muted attack score in melonDS. The host mixer played both loops of track 30 with 768 note starts, peaked at ten channels and faded to silence in eight seconds. The in-game attack still needs wiring.

- A focused melonDS replay skipped Cybil, collected two drinks and the flashlight, declined then accepted the map, and picked up the knife. The handgun retained 15 rounds and the equipped slot stayed empty. Four inspection tiles use 8 KiB of bank C. The host fixture checked six independent flags, restored visibility and the radio lock. The map preview uses the paper map palette. The window encounter has yet to start.

- The Cafe notebook uses USA point 10. A focused melonDS save followed by a cold production Continue restored the pose, 100 HP, handgun with 15 rounds, one drink, flashlight and map. The map opened on the lower screen. Host checks covered 11 slots, 540 interrupted write lengths, the fight lock and the post-fight save flags.

## Engine work

- Room descriptors select flat, indexed or streaming assets. The sector reader owns its file and buffers. The ten packaged overlays share duplicate camera road tables. The catalog, converter and enemy masks share all 45 USA 1.1 overlay IDs.
- The converter pairs 76 ordinary school doors from IPD cells and event points. Seven one-sided latches share their map and travel flags. Scripted exits and the directed restroom route retain their own rules. Additional school interiors have geometry, collision and camera roads. Room-specific pickups, enemies and events remain incomplete.
- The current production build verified 175 assets. It saved and restored a new infirmary notebook in melonDS 1.1 DSi mode. Host checks covered 21 school exit and 11 opening street sectors and four indexed interiors. The room inspector crossed from sector 0 to 1 in DSi mode.
- The music room uses disc interaction points for the blackboard poem and the piano question. Declining or leaving the keyboard returns directly to the room.
- Enemy slots support optional grab callbacks, distance unloading, animated body separation and the nearest three radio candidates. Courtyard movement passed a short DSi check. Mixed real species remain open.
- Grounded movement checks support after wall and actor pushes. The east stairs and Orridge ramp passed in melonDS. Ledge sliding approximates the PS1 response.
- Inventory follows the original menu order and stack limits. Field events handle contextual item use, arrival features and 25 original interaction points. The room inspector verified key use and lowering the drawbridge. IPD passage boundaries now block movement and sight together. Geometry and lighting share object pivots from the room stream.
- A 323,848-byte common PCM bank stays loaded. Descriptors select one additional field bank of at most 231,616 PCM bytes in the current package. Bridge and lab effects are room-owned.
- Eight scores cover ten packaged overlays. MAP0_S00 uses 2,982 notes and nine samples. Its highest instrument uses half-rate PCM. The all-layers host fixture reached the ten-channel music cap. One buffered sequence and PCM bank uses at most 462,240 heap bytes. Room changes adjust layers, and Status lowers the music while the game is paused. Hardware audio balance and timing need review.
- Dialogue and movie audio can reclaim channels from effects. The mixer protects equal priorities and rejects commands to stale handles.
- The courtyard, boiler return and church share scene playback, with timed camera and actor tracks, subtitle pages, streamed dialogue and separate skip and cancellation paths. The phone scene uses the shared waypoint sampler.
- The Midwich start includes the Pocket Radio. Both interference loops track nearby enemies and can be switched off from inventory.
- All ten packaged overlays use original environment presets. The flashlight uses a separate scenery palette and a depth-tested shirt flare. Emissive props keep their brightness as the beam moves. Native alpha blending, point attenuation and W-buffer fog approximate the original.
- Actor tint uses a single sample per actor. A stationary two-enemy courtyard probe measured 33.43 ms median draw interval in melonDS. Physical hardware and wider pacing checks remain open.
- Original overlay weather drives up to 300 snow particles. Native triangles approximate PS1 sprites and rest at the ground datum. The Old Town school exit held a 33.43 ms median draw interval with snow in melonDS.
- Lab smoke shares the snow pool. The arena flames remain procedural. All three observe the same geometry limits.
- Combat uses a separate 32-slot pool for animated blood, muzzle flashes, smoke and wall dust. Blood Color selects one of four tints.
- The shared equipment controller keeps one model, animation and sound bank resident. Four firearm profiles use disc motion and attack records. A UFO clear grants the Hyper Blaster on entering Status in Next Fear. Seven melee profiles share animated hit tests. The Chainsaw and Rock Drill have timed power, separate cold and warm poses and looping audio. The host fixture matched six drill and four saw attacks. Both motors started, paused in Status and resumed from isolated infirmary saves in melonDS 1.1 DSi mode. Campaign placements are unchanged.
- Grey Children can fall in either direction and get back up on Normal and Hard. Kick and stomp use Harry’s animated right foot. Only lethal contact credits a kill.
- B + Down jumps backward with the weapon lowered. Difficulty scales ordinary hits. Scripted actions suppress damage, and arena pressure can knock the player down.
- START opens Status directly and pauses play during combat. SELECT opens Options from Status on the default layout. The in-game Options screen includes Return to Title. Auto Load and Continue use the most recent valid notebook.
- Three layouts, switch or hold, reverse movement and camera, manual aim, Self View and ammo bonuses are wired to gameplay. Self View uses the animated head with an immediate camera swap.
- The lower screen swaps between Status and a paused map with floor selection, 2× zoom and drag controls. Optional Live mode tracks the current floor during play. The piano start assumes both Old Town and Midwich maps were collected.
- A short Power press now requests a DSi restart from ARM7. The launcher return chord remains L + R + START + SELECT. The owner confirmed the short Power restart on a physical DSi with DSpico.

## Next work

1. Load the Air Screamer after map collection and play the radio and window scenes.
2. Validate aerial combat, the death message and Pocket Radio pickup.
3. Connect the Cafe to the pre-school Old Town streets.

The [Act 1 plan](sh1dsi-act1-completion-plan.md) stops at Orridge Bridge. Reference revision `ecbb0d8e3881cf2f0cb9fa700f3bb1a74b6d34ce`. See the [engine checklist](Old%20Docs/sh1dsi_engine_completion_plan.md) and [verification archive](VERIFICATION_ARCHIVE.md).
