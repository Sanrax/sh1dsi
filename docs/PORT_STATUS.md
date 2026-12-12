# Port status

## Playable route

The DSi build starts at the Midwich piano. Harry can solve the piano puzzle,
collect the silver medallion, reach the chemistry lab and equipment room,
and use the Chemical to obtain the gold medallion. The first-floor routes
reach the infirmary notebook, the basement boiler and the courtyard. Both
medallion slots, the boiler switch, the clock tower and the underground
passage work. Harry can cross into the Otherworld, watch or skip the arrival
scene, and use the flashlight.

Grey Children patrol the normal-school courtyard. Harry can evade them
unarmed or fight them with an equipped firearm. Movement or action input
breaks a leg grab. Defeated spawn slots persist across room changes and
notebook loads.

The Otherworld route reaches reception via the north hall, side hall and
classrooms. The Picture Card opens the west hall. The restroom and west
stairs connect its floors. Harry can cross the teachers' rooms, hear the
phone call and unlatch the north-hall doors. The storage room has the Rubber
Ball. On the roof Harry can inspect the drains, use the ball and turn the
valve. After the key washes down, Harry can return to the courtyard and
take the classroom key. The upstairs west hall now leads to the north
hall and through the two west classrooms around the broken floor to the
south hall and locker room. Harry can open and reinspect the cat locker,
trigger the body scene and recover the Library Reserve Key. It opens the
passage from the upstairs north hall through the Library Reserve and
library to the upstairs east hall. The classroom key opens the northern
east classroom. Its adjoining classroom leads around the broken floor to
the south landing. Both upstairs east hall double doors unlatch from
inside the east hall. The east staircase connects both floors and descends
to the Otherworld basement approach. The downstairs stair enclosure
unlatches from the landing. The basement corridor connects to the storage
and boiler rooms. Both boiler valves move the paired doors, and Harry can
walk through once both are open. The lift beyond the gate takes Harry into
Split Head's arena for the fire introduction. Split Head circles the wheel,
lunges and changes to its open-jaw attack after taking enough damage. The
shotgun can hit the body, do extra damage through the open jaws and finish
the fight with the original collapse animation. The arena dims and plays
the Alessa movie. Harry wakes in the normal school boiler room for the
two-shot dialogue scene before control returns.
Harry can take the K. Gordon key from the boiler-room floor. The church bell
starts during the dialogue and carries into the basement stairs. Climbing
to the first floor plays the bell scene and marks Balkan Church on the
Old Town map. Notebook saves preserve both milestones.
The restored stair landing connects through the south hall to the normal
school lobby. The teacher directory records K. Gordon's address when Harry
has the key. Each front door unlatches independently and leads to the
school grounds in Old Town. Harry can walk south on Midwich Street, follow
Bradbury Street east and turn north up the alley. The gate leads to
K. Gordon’s yard. Harry can use the boiler-room key at the back door, save
at the original red pad, and exit onto the east-side street. Both house
doors and the alley gate work in both directions after unlocking. The
school closes after the key is spent. From Gordon's east door, Harry can
follow Bradbury Street, Bachman Road and Bloch Street to Balkan Church.
The first church visit plays the original entrance movie and Dahlia's
in-game dialogue. Harry can
take the Flauros and Drawbridge Key at the altar, save near the entrance,
and return to Bloch Street. The east end of Bloch Street leads up the
Orridge Bridge stairs to the control room. The outdoor route spans 21
overlapping sectors. Harry can power the panel with the Drawbridge Key,
operate the switch, save, and step past the barrier when the span is down.
Split Head can also hurt Harry and end the attempt with its bite. Game over
returns to the notebook loader. The storage room contains an ampoule and
two boxes of shells.
The first-floor west hall connects to the men's restroom, where the stall
scene reveals the shotgun.

Checkpoint saves restore Harry’s pose, health, inventory, equipment and story flags at
the infirmary, Gordon house, Balkan Church or Orridge Bridge.
The diagnostic room inspector on `diagnostics/dsi` uses the normal room
loader and keeps its own notebook files.

## Latest verification

- The red roof valve now rotates around its authored world pivot. Its
  previous transform used a pivot offset by 20 metres along Z. In
  melonDS 1.1 DSi mode, the valve stayed in its original screen area
  in all 11 sampled opening frames. It disappeared in nine of the
  corresponding samples with the old transform. The plugged drain
  still flushed the classroom key.
- Combat and the three remaining scene angle calculations use the
  same fixed-point routine as the DSi camera. The melonDS microbenchmark
  took about one-third of the original timer ticks. The locker body
  scene and the roof key flush completed. Split Head detoured around
  the wheel, which still blocked the opening shot. The courtyard
  handgun retained its four-hit damage sequence and defeated slots.
- The normal courtyard now uses the IPD heights for 119 wall splits.
  Grey Child movement, sight, and combat queries use vertical position.
  The 88-asset conversion uses manifest version 10. Host wall fixtures
  checked rays above and below sloping walls. In melonDS 1.1 DSi mode,
  Easy, Normal and Hard spawned the expected actors, the grab could be
  escaped, and four handgun shots cleared the same spawn as before.
- The Otherworld courtyard intro now runs its authored camera targets
  and retains camera velocity through the handoff. Over 131 USA 1.1
  chase updates, the host replay's peak eye error was 140 Q12 units.
  The full scene and the Start skip both returned to road 54 in
  melonDS 1.1 DSi mode. The full scene's eye was within 12 Q12 units
  at the handoff.
- The restored South Hall courtyard door now shows the MAP1_S06
  broken-door notice. A melonDS 1.1 DSi replay also crossed that door
  in both directions before Split Head. The medallion camera uses
  explicit Q12 view coordinates. The ARM9 room object disassembled
  identically before and after changing the camera constants.
- Room arrival scenes and their resources now start through the field
  dispatcher. The notebook capture and restore own the church film and
  dialogue flags. melonDS 1.1 DSi replays covered the phone room round
  trip, Otherworld intro, restored-school bell, boiler lift and arena
  intro, and repeat arrivals at the church and bridge. After Dahlia's
  scene, a seeded notebook approach saved through the normal menu.
  A cold DLDI load restored both church flags and the saved pose.
- Bank B now holds ordinary enemy textures, and the piano cursor uses
  Bank F. In melonDS 1.1 DSi mode, three synthetic species drew in
  an Old Town sector that filled Bank D, then kept their textures
  through two sector swaps. Piano cursor captures matched the previous
  layout at both tested positions.
- Game Over now releases field events and their audio and overlays
  before the notebook menu. Forced interruptions in melonDS 1.1
  DSi mode stopped the phone voices and both drawbridge loops,
  restored the church map's texture bank, and returned to the Music
  Room. The cancellations kept Harry's position and the already
  committed bridge power flag. A fatal Grey Child hit also reached
  Game Over and loaded the version 5 infirmary notebook.
- Rooms can load three species assets and update up to six actors
  in original map-spawn order. The encounter layer shares one
  grab owner. In melonDS 1.1 DSi mode, Grey Children rendered
  alongside two synthetic species and a handgun shot hit only the
  nearer probe. A host fixture checked obstructed targeting, grab
  ownership, duplicate slots and failed-load cleanup.
- Gunfire and camera focus now select targets through the shared
  encounter layer. In melonDS 1.1 DSi mode, four handgun hits
  reproduced the previous courtyard damage sequence and the
  defeated slots stayed clear after a room round trip.
- Three independent enemy texture and palette slots passed the
  Bank D/E readback in melonDS 1.1 DSi mode. The courtyard
  averaged 33.423 ms per submission over 120 intervals
  with a maximum of 33.565 ms. Handgun defeat and the courtyard
  round trip passed with the Grey Child assets in the first slot.
- The encounter loader owns spawn eligibility and defeat flags.
  Grey Child behavior lives in `enemy_stalker.c`. Focused
  melonDS 1.1 DSi runs checked Normal, Easy, Hard, grab damage,
  escape and handgun defeat. Both cleared courtyard slots
  stayed empty after leaving through the South Hall and returning.
- Room descriptors now drive entry scenes and resource loading.
  melonDS 1.1 DSi replays covered the phone resource lifetime,
  the Otherworld intro, the restored-school church bell, the
  boiler lift and arena intro, and repeated church and bridge
  arrivals. The first church visit also played the movie and
  returned control after a dialogue skip.
- Door locks now live on the directed doors. In melonDS 1.1
  DSi mode, focused routes covered the original and restored
  stair latches, both school exits, the Otherworld hall latches,
  and the library and Gordon keys. The touch inventory used
  the classroom key and removed one from the stack.
- Door sound pairs come from the USA 1.1 transition records.
  Focused melonDS 1.1 DSi routes selected all nine converted
  pairs and kept the tested stairs silent. The local asset
  package uses manifest version 9.
- The room loader uses the current converter's formats. The
  regenerated 88-asset manifest matched the installed package.
  A melonDS 1.1 DSi audit loaded 57 room variants and all 25
  sector payloads, including the east hall and restroom aliases
  and the restored boiler. New Game, both lab doors and the
  statue skip passed with the regenerated assets.
- Removed the remaining room-specific camera fallbacks. The host
  audit initialized a shared road at 238 doorway arrival poses,
  including 112 rail starts. In melonDS 1.1 DSi mode, the
  restored South Hall and courtyard kept their existing two-way
  link and used the destination roads. The East Corridor stair
  round trip and seeded Midwich doorway replays passed.
- The Music Room, Chemistry Lab and Equipment Room start on the
  shared camera roads. In melonDS 1.1 DSi mode, the New Game eye
  matched USA 1.1, the three entrances stayed within 2 Q12 units,
  and the regular doorway triggers worked in both directions.
  Harry crossed the lab and equipment aisle road boundaries both ways.
  The statue pour held its authored shot and returned to the original
  road 20 eye after both completion and a skip during the pour.
- Balkan Church uses MAP2_S01 roads 9, 8 and 7 alongside
  the authored dialogue and altar cameras. Both dialogue
  handoffs matched the first USA 1.1 gameplay eye in host
  comparisons. The eye stayed within 42 Q12 units over
  237 following updates. The altar handoff matched the
  first eye and stayed within 12 Q12 units over 34 updates.
  In melonDS 1.1 DSi mode, completing and skipping the
  dialogue reached the same original eye. The altar shot
  held through both item pickups and released on departure.
  A separate replay used the authored church exit point
  and matched the first Bloch Street eye on road 6.
- The Orridge Bridge control room uses MAP2_S00 roads 95 and 94.
  The stair-side entrance eye matched USA 1.1. Across 120
  updates and both road changes, the largest host eye difference
  was 25 Q12 units. A melonDS 1.1 DSi replay walked around the
  furniture, used the Drawbridge Key and lowered the span under
  the panel camera, then walked back and returned to Bloch Street.
- The Old Town streets and Gordon yard use their MAP2_S00 roads.
  In the host comparison, both school exit eyes matched USA 1.1,
  and the maximum eye difference while walking was 44 Q12 units
  over 332 updates. Both yard arrival eyes matched. In melonDS
  1.1 DSi mode, both school doors completed the ramp walk and
  return trip. The yard switched roads between its two doors,
  and the camera stayed active across the sector boundary on
  Bloch Street in both directions.
- Gordon's house uses the MAP2_S00 camera roads. Both
  entrance eyes matched USA 1.1 in melonDS 1.1 DSi mode.
  Harry crossed the hall in both directions and used both
  doors. The converter now opens the seam where the two
  floor surfaces meet at walkable height. Regenerate the
  local assets to pick up the collision correction. The
  host camera comparison stayed within 10 Q12 eye units
  across 320 updates.
- Split Head's arena uses MAP1_S05 road 70 after the fire
  introduction. In melonDS 1.1 DSi mode, the full introduction
  matched the original first gameplay eye and the skipped
  introduction differed by 6 Q12 units. Both started at
  projection 376 and returned to 224. Search tracked the
  live boss, then released back into walking. A seeded
  shotgun victory held Harry in place during the fade,
  played all 248 Alessa movie frames, and returned control
  in the boiler room on road 62. The host comparison
  stayed within 19 Q12 eye units across 279 USA 1.1 updates.
- The clock tower passage uses MAP1_S00 roads 50 and 51.
  Both USA 1.1 ladder handoffs matched in the host comparison,
  and the camera stayed within 17 Q12 eye units over 474 updates.
  A linked melonDS 1.1 DSi run descended from the main tower,
  walked to the far tower, climbed up, skipped the descent, and
  crossed back onto road 50. The first eyes differed by at most
  7 Q12 units.
- The two clock towers use MAP1_S00 fixed roads 52 and 53.
  Their eyes and watch coordinates matched 2,319 USA 1.1
  samples. In melonDS 1.1 DSi mode, the courtyard entrance
  and both ladder ascents selected the original fixed eyes.
  Both hatches still led down to their passage landings.
- Door arrivals now use the original map points, heading and
  placement rule. The restored lobby uses roads 12 and 13.
  In melonDS 1.1 DSi mode, the South Hall eye differed by
  20 Q12 units and both street entrance eyes matched. All
  three round trips passed. A 240-case audit found no changes
  to the existing door spawn positions or headings.
- The upstairs School Corridor uses MAP1_S01 road 18. In
  melonDS 1.1 DSi mode, the Music Room doorway used a direct
  warp and the East Corridor doorway used the original rail.
  The two starting eyes were within 2 Q12 units of USA 1.1,
  and both return crossings worked.
- The normal-school boiler room uses its original roads. The
  full and skipped wake-up scenes resumed movement on road 62
  at the same first eye in melonDS 1.1 DSi mode. The normal switch
  set its power flag and the return door picked up the basement
  rail. The largest eye difference over 261 USA 1.1 updates after
  the scene was 38 Q12 units.
- The normal-school basement stair uses road 60 before and
  after the boss. In melonDS 1.1 DSi mode, both stair crossings
  worked in both overlays, with a maximum initial eye difference
  of 127 Q12 units. Both boiler doorway eyes matched USA 1.1,
  and their rails released into chase. Stair entries now use
  the shared camera on every connected floor.
- The ground-floor landing uses road 8 and the authored South
  Hall doorway rail. In melonDS 1.1 DSi mode the doorway eye
  matched USA 1.1, and the two stair arrivals stayed within 126
  Q12 units. Playing or skipping the church bell scene returned
  to the shared road within 23 Q12 units of the original first
  eye. Walking resumed in both cases.
- The infirmary uses roads 39–41 before and after the boss. Eight
  USA 1.1 walking replays crossed every road boundary both ways,
  with a maximum eye difference of 15 Q12 units over 363 updates.
  Cold-loading the desk and crossing back from the South Hall in
  melonDS 1.1 DSi mode matched the original camera eyes in both
  overlays.
- The normal-school East Corridor uses MAP1_S01 road 16 from
  both doors and the ground-floor stairs. In seeded melonDS
  1.1 DSi runs, the School Corridor doorway eye matched USA 1.1
  before the rail released into chase. The stair arrival eye
  was within 92 Q12 units. The replay crossed both routes in
  both directions.
- The locker room uses its original roads and the shared scripted
  eye and aim. Across 1,082 USA 1.1 updates the eye stayed within
  5 Q12 units. In melonDS DSi mode the entry eye matched, the aisle
  returned to both roads, and the full and skipped inspections
  restored the waiting and moving shots. The full replay collected
  the Library Reserve Key and returned to the upper south hall.
  A seeded walk in melonDS averaged 33.408 ms before the change
  and 33.429 ms after it over 30 render intervals per build.
- The men's restroom uses the original chase and fixed-angle roads.
  In melonDS DSi mode the stall scene returned to the original eye,
  the shotgun pickup loaded six shells, and the return door kept
  the shotgun and entered the west-hall rail. Across 95 USA 1.1
  camera updates after the scene, the eye stayed within 6 Q12 units.
- Both women's restrooms use their original fixed-angle roads.
  The USA 1.1 aisle replays matched the eye, watch offsets and
  switches in both overlays. In melonDS DSi mode the camera
  switched around both stall partitions and picked up the
  original west-hall rails on exit.
- The Otherworld boiler room uses its three original fixed-angle
  roads and the shared eye movement for the gate interaction.
  Across 559 USA 1.1 updates, including two returns from the
  gate menu, the largest eye difference was 16 Q12 units (0.004 m).
  The first eye matched in melonDS DSi mode. The replay operated
  both controls, crossed the open gate in both directions and
  returned to the basement rail.
- The Otherworld basement stair and storage room use the shared
  MAP1_S02 camera. The three doorway eyes matched USA 1.1 in
  seeded melonDS DSi runs. The storage round trip worked and
  the storage and boiler return rails released into chase. The
  stairs crossed both ways, with an initial eye difference of
  128 Q12 units going down and 106 coming up.
- The roof and roof stairs now use the shared MAP1_S03 camera. A
  seeded melonDS DSi round trip crossed the stair and door in both
  directions and switched between roof roads 60 and 61. The first
  eye was within 128 Q12 units of USA 1.1. The largest eye error
  across 1,220 complete reference updates was 40 Q12 units. Both
  valve outcomes restored movement, with the first eye within
  3 Q12 units of USA 1.1.
- The Otherworld south hall, reception and teachers' rooms now use
  the shared MAP1_S02 camera. Nine doorway arrivals ran in melonDS
  DSi mode with the original roads and a maximum initial eye error
  of 3 Q12 units. The south-hall rail released into chase, and the
  east door worked in both directions. The largest eye error over
  1,416 complete USA 1.1 direct-arrival chase updates was 70 Q12
  units (0.017 m). In seeded full and skipped phone replays, the first
  gameplay eye stayed within 15 Q12 units of USA 1.1 and walking
  resumed under the shared camera. The touch replay retained the
  Picture Card and crossed the unlocked door into the west-hall rail.
  A matched walk in the teachers' room averaged 33.430 ms per
  render submission before and after migration in melonDS DSi mode.
- The doorway rail now uses Harry's animated head for the original
  close-range watch blend, aim speed and roll. Across 634 blended
  updates in the USA 1.1 courtyard, north, infirmary and lab route
  replays, the largest watch-target error was 279 Q12 units (0.068 m).
  The largest pitch or yaw error was 3 Q12 angle units and the roll
  error stayed within 2. In melonDS DSi mode, the infirmary
  doorway turn reached a blend weight of 1433 and tracked camera
  roll while the rail was active. The route still crossed between
  South Hall, the courtyard, infirmary and First Floor.
- South Hall now uses the shared doorway rail and chase camera.
  The USA 1.1 courtyard and infirmary replays covered three arrivals
  and 277 rail updates. The target matched and the largest rail-eye
  error was 7 Q12 units. The eye stayed within 46 Q12 units over 125
  chase updates. In melonDS DSi mode, the courtyard,
  infirmary and First Floor arrivals matched the PS1 initial eye.
  The two walking replays released into the shared chase camera.
  After the boss, the infirmary and lobby arrivals used MAP1_S06.
- Both normal-school courtyard arrivals now use the original MAP1_S00
  rail and shared chase road. In two USA 1.1 replays, the rail target
  matched over 147 updates. The rail eye stayed within 6 Q12 units.
  Across 116 chase updates the largest eye error was 16 Q12 units.
  The previous discrepancy came from VBlank samples taken while the
  camera was updating. In melonDS DSi mode, the south and north
  doors entered and released their rails while Harry walked or ran.
  A round trip crossed all four door directions with both Grey
  Children active in the courtyard.
- The normal-school North Hall now uses the original MAP1_S00 entry
  rail and chase road. In the USA 1.1 replay, the rail target matched
  over 70 updates. The eye stayed within 4 Q12 units on the rail and
  68 over 80 chase updates. In melonDS DSi mode, the first eye matched
  the PS1 at (546816, -8003, 767590). Walking partway into the hall
  and turning released the rail. The return door reloaded both
  courtyard actors.
- Grey Child swipes and leg grabs now use a shared four-step sweep.
  The knife aims from the animated hand and the swipe starts at the
  authored stride-dependent key. Across six USA 1.1 courtyard
  replays, the host matched 23 attack samples, including 10 swipe and
  three grab contacts. The maximum blade aim error was two Q12 angle
  units. In melonDS DSi mode, a grab landed on key 472.21 and a swipe
  from a two-key offset dealt damage before Harry escaped. The
  unarmed round trip and the Split Head wheel obstruction passed.
  The later wall-height migration applies to this courtyard.
- The Grey Children now use 107 original collision keys from MAP1_S00.
  The host matched ten fields across 1,866 complete USA 1.1 snapshots,
  including 26 blends. Ten captures interrupted an update, as checked
  against the adjacent snapshots. In melonDS DSi mode, walking used
  the separate body and projectile radii. Grabbing kept the body
  cylinder active and disabled the projectile cylinder until release.
  In a seeded fight on the courtyard floor, four handgun hits defeated
  the remaining actor and the notebook kept its spawn cleared across
  a cold boot. An unarmed run through the courtyard and back retained
  full health and reloaded the collision data on return. The Split Head
  wheel blocked the opening shotgun shot.
  Manifest version 7 adds the collision keys to the 88-asset package.
  The original courtyard lighting remains pending.
- Grey Child alert, swipe, pain and grab voices use the original
  MAP1_S00 bank. The four ARM7 samples played at 4,231, 9,378, 11,230
  and 9,518 Hz in melonDS DSi mode, matching the USA 1.1 SPU pitches.
  The shared mixer applies the original distance falloff and converts
  stereo balance to DSi pan. Native room exit released the bank and
  its channels, and re-entry reloaded it. Manifest version 6 packages
  88 local assets. Regenerate the package for this build.
- The normal courtyard uses the MAP1_S00 Grey Child spawns and the
  original actor and Harry reaction animations. melonDS 1.1 DSi
  replays checked Easy, Normal, Hard and a cleared spawn against USA
  1.1, then exercised a leg grab and escape. A seeded handgun fight
  cleared the surviving slot. The infirmary overwrite and cold
  reload kept both slots clear when returning to the courtyard.
  A separate unarmed replay crossed to the north hall with 73 HP and
  returned. A fatal grab reached game over and reloaded the infirmary
  notebook. The Split Head wheel still blocked the opening shotgun
  shot. Across the two-enemy runs, geometry peaked at 1,314
  polygons and 4,921 vertices.
- Notebook version 5 stores the PS1's 45 per-overlay enemy masks.
  The host fixture checked all 524 partial-write lengths, checksum
  recovery and obsolete-version rejection. In melonDS 1.1 DSi mode,
  the production ROM loaded a seeded infirmary notebook, overwrote
  it and cold-loaded the new copy through virtual DLDI. Health,
  difficulty, equipment, magazines, school event flags and the
  seeded clears in two different maps survived. Earlier development
  notebooks are obsolete. Enemy defeat logic and physical console
  SD verification are pending.
- Split Head uses the shared actor mesh and animation loader. In
  melonDS 1.1 DSi mode the room inspector loaded the boss, released
  the model when leaving and loaded it again on return. The inspector's
  static BSS fell by 425,264 bytes. The arena now owns the boss PCM and
  model allocations. Peak arena memory and frame times remain unmeasured
  for this change.
- A USA 1.1 courtyard replay recorded two Grey Children using MAP1_S00
  slots 2 and 3, their patrol and pursuit states, and their leg grab
  and swipe attacks. The host decoded and skinned all 507 original
  keyframes with the shared loader. The encounter is still pending
  in the DSi port.
- The handgun and shotgun use a shared firearm controller and preserve
  their own magazines. Shotgun timing, ammo, effects and poses matched
  the previous controller over 51,200 host ticks. The handgun replay
  measured a 32-VBlank held-fire cadence in USA 1.1. In melonDS 1.1
  DSi mode, touch switched weapons and reloaded the shotgun. The
  handgun topped up on aim, fired through its reserve, and entered the
  empty-click loop. Split Head lost 92 health units from one body hit
  in a separately seeded replay. The café acquisition remains ahead
  of the playable route.
- An earlier production ROM replay loaded 9 handgun rounds,
  loaded the three spare rounds and fired once. A notebook overwrite
  and cold restart in melonDS DSi mode restored 11 rounds and the
  equipped handgun, along with the unchanged shotgun inventory.
  The rebuilt manifest version 4 contains 87 assets.
- Touch Use activated the Chemical, Picture Card and Rubber Ball
  puzzles from seeded poses in melonDS 1.1 DSi mode. The three
  items remained in inventory. The USA 1.1 rooftop replay confirmed
  that plugging the drain sets the used-ball flag and leaves
  one Rubber Ball in inventory.
- Shotgun hit geometry, aim, pellet spread and damage run through
  the shared combat evaluator. The previous evaluator and the shared
  version agreed on damage and RNG state across 10,000 host cases.
  In melonDS 1.1 DSi mode, the wheel blocked the first shot and body
  hits registered. The first fight replay ended in Harry's death after
  a vulnerable hit. A separate replay seeded Split Head at 4,751 HP
  and verified the open-jaw hit and collapse.
- The arena search uses Split Head's distance and original character
  height anchor. The target matched all 56 active search samples in
  USA 1.1. In melonDS 1.1 DSi mode, the search eased to the enemy-aware
  view and returned to the arena view on release. The arena's normal
  camera and introduction still use their existing poses.
- The Equipment Room's west aisle uses the original fixed angles,
  height interpolation and road switch boundaries. Both USA 1.1
  crossings matched the selector. Across 226 updates the largest
  target error was 14 Q12 units and the largest eye error was 50.
  In melonDS 1.1 DSi mode, walking both ways from a seeded aisle pose
  reached the corresponding road. Turning and holding search kept
  each road's authored framing. Equipment Room arrival uses the
  original chase bounds and pullback. The initial eye matched the PS1
  and the next 87 updates stayed within 26 Q12 units. The native room
  picker exercised the normal destination spawn, walking away from the
  entrance and returning through the door to Upper North Hall.
- The music-room doorway uses the original fixed-angle road and
  shares the chase evaluator with Upper North Hall. Two USA 1.1
  arrivals supplied 183 camera updates. The largest per-axis eye
  error was 51 Q12 units and the fixed watch vector matched. The
  production ROM made the round trip through the corridor in melonDS
  1.1 DSi mode and eased into the chase view after reentry.
- All three arrivals into Upper North Hall use the original camera
  rail. In 175 USA 1.1 updates the target matched, and the eye stayed
  within 6 Q12 units. The chase handoff retained the rail eye, velocity
  and look angles. The range and turn exits passed in melonDS 1.1 DSi
  mode.
- The door between Upper North Hall and East Corridor also uses the
  original rail on the reverse trip. Across 58 rail updates and 32
  chase updates in USA 1.1, the largest eye error was 6 Q12 units.
  A melonDS 1.1 DSi replay used the door in both directions and
  walked off the rail into East Corridor chase.
- The converter extracts 247 original transitions between the eight
  route overlays. Their source and destination points select the rail
  flag at the hall doors. The current 86-asset package passed the host
  and boot manifest fixtures. In melonDS 1.1 DSi mode, all three hall
  arrivals activated the rail and the return into Equipment Room ran
  its regular chase road.
- The music room, Chemistry Lab and Upper North Hall now follow PS1
  look-angle acceleration and framing. Given the original eye and
  watch targets, the port matched yaw and stayed within one Q12 angle
  unit in pitch across 120 updates, including a held search and release.
  In the production ROM on melonDS 1.1 DSi mode, the music-room search
  eased from yaw 650 to 873 and returned to 650 without moving Harry.
  The two lab switches also passed with the new framing.
- Upper North Hall uses the original chase bounds and character
  exclusion radius. In 350 USA 1.1 camera updates, the largest per-axis
  target error was 48 Q12 units and the largest eye error was 22 Q12
  units. An instrumented melonDS 1.1 DSi run exercised the East
  Corridor handoff, walking, backtracking and turning in place. The
  evaluator took 36.88 μs on average and 72.57 μs at peak across 135
  updates in the emulator.
- PCM playback uses per-playback handles and tracks the owning sample
  buffers. Buffer release waits for the ARM7 stop commands. The host
  fixture checks channel reuse and stereo stops. In melonDS 1.1 DSi
  mode, the phone and Dahlia scenes skipped back into play, and the
  shotgun stall finished and released its samples.
- The piano loader uses the current converter format and validates the
  full tone table at startup. In melonDS 1.1 DSi mode the current package
  opened the music room. A legacy piano header stopped at the invalid
  game-data screen.
- The Chemistry Lab camera uses the original road data and warp flags.
  Two USA 1.1 replays matched road selection and horizontal eye
  coordinates across 864 samples. The maximum vertical eye error was
  2 Q12 units. The largest watch error was 167 Q12 units during movement
  and 47 Q12 units with Harry's position unchanged. Both switches ran
  in melonDS 1.1 DSi mode with gameplay input from seeded poses.
- Active field scenes share update and drawing dispatch, flashlight
  locks and room-return effects. In melonDS 1.1 DSi mode, movement
  stayed locked during the arena introduction and Start skipped it.
  Start also returned from the church-bell map with Balkan Church marked.
  Dahlia's dialogue finished and returned to the altar.
- Harry and Split Head share the fixed-point pose evaluator. The host
  fixture covers skeletal transforms and weapon layering. Split Head
  and Dahlia share mesh submission. The room inspector loaded both in
  melonDS 1.1 DSi mode, displayed Dahlia's dialogue and returned to play.
- Holding L uses the original look-ahead distances for the current
  camera road. The music-room USA 1.1 trace held the expected watch
  target across 90 VBlanks. In melonDS DSi mode, pressing and releasing
  L changed the view and restored the original framing. Enemy-aware
  look targets and search-angle smoothing remain open.

- The sector index allocates space from each map's file and prefetches
  adjoining sectors along Harry's movement. The Old Town conversion
  reproduced the previous 21-sector file byte for byte. A 30-sector
  host fixture passed, and melonDS DSi mode streamed from sector 17 to
  18 on Bloch Street and back. The Gordon alley warp loaded sector 5.

- X opens the original school or Old Town paper map on the top screen.
  In melonDS DSi mode, the music-room marker appeared on 2F, L opened 1F,
  and the page scrolled. Closing restored the room and Harry's pose.
  This first viewer shows Harry's position. Puzzle and door annotations
  still use the specific scenes that already draw them.

- The room renderer and actor loaders share texture-bank and palette
  boundaries. Split Head, the locker scene, Dahlia and the church altar
  use the same bounded texture upload. In the melonDS DSi room
  inspector, Split Head loaded and Dahlia displayed dialogue, then
  returned control with the altar items visible.

- Asset conversion writes a versioned manifest for all 84 local data
  files. `make sdcard` verifies their full checksums. In melonDS DSi
  mode, the same package opened the music room through virtual console
  SD and DLDI. Removing `eastdoor.dat` stopped boot on both drives and
  identified the missing file. Boot checks the size and prefix of each
  file to keep SD reads small.

- The original sidestep and quick-turn clips now run through the shared
  player collision path. In melonDS DSi mode, both sidesteps reached the
  USA 1.1 speed of 1.25 m/s. In the music-room fixture, the left sidestep
  finished within 8 Q12 units of the PS1 position and the right sidestep
  met the piano obstacle in both builds. The quick turn reversed Harry's
  heading from 1024 to 3072 and finished within 1 Q12 unit of the PS1
  position. L with Left or Right sidesteps. L with Down quick-turns.

- Holding B with Up runs using the original Harry animation. In the music
  room, melonDS DSi mode reached the same 3.5 m/s speed as USA 1.1.
  Walking reached 1.4 m/s and releasing both controls let Harry stop.
  Room descriptors now provide the overlay and asset path for 56
  locations. Running uses the original overlay's 3.5, 4 or 5 m/s speed
  zones. The host fixture tested the inclusive bounds, including
  overlapping Old Town zones. The remaining lower-body transitions
  still need to be ported.

- Extracted the USA 1.1 camera roads for the school's six overlays, Old
  Town and Balkan Church into a local 13,192-byte file. Across five PS1
  replays the shared selector matched 7,353 VBlank samples and all 12
  road switches. The music room's stationary road matched the eye
  position exactly, and the largest watch-coordinate difference was
  47 Q12 units (0.012 m). In melonDS DSi mode the build rendered that
  road through a turn and a walk. The two chase roads now use the
  original acceleration and damping rules. In the USA 1.1 trace,
  89 individual eye updates agreed within 2 Q12 units per axis.
  In melonDS DSi mode the eye moved between both roads and back.
  The broader camera modes and door handoffs still need migration.

- In melonDS 1.1 DSi mode using virtual DLDI, touch opened the inventory and
  examined a Health Drink. It healed Harry from 41 to 81 HP and used one
  drink. A First Aid Kit capped health at 100 HP and an Ampoule set the
  recovery timer. Touch unequipped the shotgun, loaded four shells and
  equipped it again. The infirmary notebook restored the result on a cold
  load. The host fixture recovered the preceding save at all 344 partial
  write lengths of the current schema.
- Touch Use and the existing Select shortcut call the same world item
  handlers. The USA 1.1 replays retained the Chemical after opening the
  hand, the Gold Medallion after placement and the Picture Card after
  unlocking reception. The Library Reserve, classroom and K. Gordon
  door events consume their keys as in the original map code. The
  existing route still needs a continuous touch-inventory replay.

- The versioned game-state save replaces the SHCD format. It stores health,
  equipment, difficulty, inventory and an event bitmap using original IDs for
  the Picture Card door, west-hall latch and phone call. The notebook labels
  older development saves and can reuse their slots.
- The host fixture recovered the previous A/B copy across all 340 partial
  write lengths and rejected a corrupted checksum. In melonDS 1.1 DSi mode
  over virtual DLDI, accepting the infirmary Health Drink added it to the
  inventory. A separate save loaded with 41 HP, two first-aid kits, and the
  three school events. Readying the shotgun transferred four of five spare
  shells to the magazine. The new amounts survived an overwrite and cold
  reload. Virtual console SD loaded the preceding schema during bring-up.
  Its overwrite did not produce a replacement copy in that replay.
- Map messages now average the original glyph coverage when scaling to
  256 pixels. The hand inspection in melonDS preserved the small strokes in
  “old man's hand” with the original font and spacing.
- Re-extracted wall decorations with more clearance in both courtyards,
  the music room and its corridor, the south and north halls, the
  infirmary, the tower passage and the Otherworld lobby and east hall.
  The music corridor loaded and rendered through a door entry and turn
  in melonDS. The full decoration sweep still needs a hardware retest.
- Door and stair arrivals now share destination-local camera setup and
  keep Harry in frame while the watch target responds to input. In
  melonDS 1.1 DSi mode, stationary turns changed the view in the school
  lobby, 2F north hall, equipment room, infirmary and Otherworld east
  landing. The 2F east stair arrival also framed Harry. The basement
  alcove used the floor camera on the same side of the ramp as the PS1.
- In both 2F east and north hall door directions, the USA 1.1 PS1 game
  left Harry at the arrival position until input. His head was visible
  at rest and turning changed the view. The port uses extra clearance
  for its near plane. The music corridor uses the sampled settle road.
  Both versions followed from behind on the tested southbound walk in
  the Otherworld 1F east hall.
- Restored authored wall and fence edges in the normal school. Nine
  collision probes passed in melonDS 1.1 DSi mode across the 2F east
  hall, 1F east landing, basement stairs, south hall and courtyard.
- The Rubber Ball uses a close inspection projection. In melonDS 1.1 DSi
  mode it stayed in front of the storage room desk at two rotations.
- The school uses the original jammed-door facing triggers, message and
  handle sound from the USA 1.1 disc. A melonDS 1.1 DSi run over virtual
  console SD opened and dismissed the notice twice at the 1F east
  landing. The door stayed closed.
- A melonDS 1.1 DSi replay walked from Balkan Church along Bloch Street
  and up the Orridge stairs over virtual console SD. It streamed four
  sector changes and entered the room at the PS1 position and heading.
  The stair supports retain source collision heights so Harry can walk
  above them. The outdoor span blocked movement when raised and admitted
  it after lowering.
- The production ROM tested the keyhole, Drawbridge Key, switch decline
  and retry, and the 4.19-second span movement over virtual DLDI.
  A focused pad test wrote and cold-loaded an SHCD checkpoint with the
  bridge lowered. The port uses the stair-side control room.
- Packing cutouts into unused texture rectangles kept the street within
  208 KiB of scenery VRAM per sector. A host comparison checked 92,853
  face rectangles across Old Town, the church and the control room for
  unchanged texel colors and UV coverage.
- The Dahlia scene uses the original CHRC camera and actor transforms,
  character meshes and motion, and all 20 XA voice cues. The DS streams
  the dialogue a cue at a time. Motion is interpolated between native
  keyframes on the DSi and cue times follow the USA 1.1 trace.
- In melonDS 1.1 DSi mode over virtual console SD, the dialogue reached
  all 20 cues and returned control at the PS1 pose. A virtual DLDI run
  loaded an SHCB church save, skipped the dialogue, walked to the altar,
  declined the Flauros, then collected it and the Drawbridge Key. An
  SHCC save restored both items and skipped repeat dialogue on cold boot.
- A melonDS 1.1 DSi replay walked from Gordon's east door to Balkan Church
  over virtual console SD, streaming eight sector changes. Both church
  door arrivals matched the PS1 trace. The movie presented all 208 frames
  in 13.87 seconds with zero drops and played once across two entries.
  The replay walked the aisle and opened the save pad. The production ROM
  wrote and cold-loaded an SHCB church checkpoint over virtual DLDI.
  A host test verified compatibility with older SHCA saves.
- The church uses the original geometry, collision data and camera
  roads. Its fog is lighter than the PS1 reference. The two-chunk
  street sectors can clip scenery outside the connected route.
- A melonDS 1.1 DSi replay over virtual DLDI checked the alley gate’s
  collision, the keyless lock, the key notice, both directions through
  all three doors, and the post-key school message. The six arrival poses
  matched the PS1 trace. The gate uses the original MAP200 VAB effects.
  A save at Gordon’s red pad cold-loaded the house, pose and unlocked state.
  The console-SD replay verified the same route and loaded that checkpoint.
- The new SHCA checkpoint version preserves SHC9 reads. A host test
  verified round-trip state, pose bounds and the key prerequisite.
  melonDS 1.1 stalled at `fclose` on virtual console SD. A standalone
  BlocksDS DSi program reproduced it with a 40-byte file. The emulator's
  single-sector write fix merged after the 1.1 release.
  [melonDS SD/MMC fix](https://github.com/melonDS-emu/melonDS/pull/2438)
- The house uses the original model stream, save pad and fog tint.
  Town music layers and house supply pickups are pending.
- A melonDS 1.1 DSi replay over virtual console SD walked from the west
  school door to the Gordon alley gate through five sector switches. The
  final build also verified all five switches and a reverse switch with
  seeded approach poses. A sector prefetches up to 8 KiB per update and
  submits commands packed by the asset converter. Activation took
  15.75–28.18 ms in melonDS.
- The wider streets and both fixed alley gate views use the original
  camera roads. The route uses original collision planes and models.
  Snowfall, outdoor enemy encounters and sectors beyond the route remain
  pending.
- In melonDS 1.1 DSi mode over virtual console SD, a focused replay went
  through the west door, crossed the ramp and chunk seam, then returned
  to the original west lobby pose. A separate replay opened the east
  latch and returned through it with the west latch still closed. The
  measured approach floor rose from
  −8000 to −5536 Q12 in the PS1 coordinate system, matching the reference
  samples. The sector uses the original geometry, textures and collision
  surfaces with a quarter-metre
  floor lookup and a DSi fog ramp. Snow and the neighboring chunks are
  pending. Peak recorded usage was 830 polygons and 3,173 vertices.
- The original post-boss exit returns control outdoors immediately. The
  cafe departure scene in an earlier seeded replay came from an unset
  opening-story flag.
- A focused melonDS 1.1 DSi replay over virtual console SD walked from the
  restored stair landing, unlatched the south hall and lobby, read the
  directory, and unlatched both front exits. The original arrival poses
  in the south hall and lobby matched the PS1 trace. Walking into the
  closed front doors stopped at Z = 16.741 m. The return through the
  lobby entrance kept the flags, and the bell loop played throughout.
- The PS1 replay confirmed the four separate latches and the directory
  event. SHC9 round-tripped the latches and address clue and read SHC8
  with those flags clear. The upper lobby windows currently show a black
  backdrop where the PS1 shows exterior fog.
- A focused melonDS 1.1 DSi replay climbed from the basement over virtual
  console SD and checked both subtitle pages, the map pan, the church
  circle fade, and return to control. The same bell channel played
  through the stair transition and the map. Start completed the event
  during either the hall dialogue or map. Loading a marked SHC8 save
  did not replay the scene on ascent. A host check round-tripped the
  marker and read SHC7 with the marker absent.
- The PS1 replay measured 999 VBlanks from event start to control
  return. The port follows that timing with original map art and a
  hardware-scrolled bitmap. It uses a DSi fog ramp, a fixed stereo pan
  for the entrance shot, and whole subtitle pages. The map spans the
  native viewport with continuous tile edges.
- A focused melonDS 1.1 DSi replay over virtual console SD walked from
  the wake pose to the key, declined, accepted on retry and returned
  from the basement stairs with the key held. A cold load from a
  checkpoint with the key kept the prop hidden. The boiler loop played
  during dialogue and quietened at the stair entry.
- In the original PS1 replay, the first pickup attempt declined the key
  and returned control after 265 VBlanks. Accepting it on the second
  attempt returned control after 255 VBlanks and added item 71. The port
  uses the original floor and inspection models, map text, and kneel and
  rise clips. Its chase camera uses a different angle at the pickup.
- PCM correlation against the PS1 capture identified the restored boiler
  loop as the church bell from MAP106 VAB. Stairway volume follows Harry's
  elevation, then the same loop carries into first-floor gameplay.
- A host checkpoint check round-tripped the key in SHC7, rejected a key
  flag without the boss clear flag, and read SHC6 with the key absent.
- A focused melonDS 1.1 DSi replay over virtual console SD beat the
  seeded Split Head fight and skipped the movie into MAP1_S06. It checked
  both camera poses, the flashlight reveal, all five subtitle lines and
  both stereo XA cues. Harry stayed in place during dialogue and could
  walk afterward. Start during voiced dialogue stopped both voice
  channels and restored control. The scene lasted about 25 seconds in
  the emulator, following the PS1 replay's 1,485-VBlank duration. It uses
  the port's flashlight shading and shows each subtitle at once. The
  flashlight glow sprite is still pending.
- A focused melonDS 1.1 DSi run over virtual console SD fired the final
  shotgun shot from a seeded fight, held Harry in place through the
  victory fade and played all 248 frames of the original Alessa movie in
  16.547 seconds with zero dropped frames and both stereo channels active.
  The movie uses 256 × 166 video centred on the top LCD. The port uses a
  linear arena light fade.
- A host checkpoint check read the previous SHC5 format and round-tripped
  the boss clear flag and ammo through SHC6.
- A focused melonDS 1.1 DSi run over virtual console SD verified lunge
  damage and stagger, the fatal jaw closure, the game-over and tip screens
  and reloading an infirmary checkpoint. It used the original reaction
  frames and bite sounds from the verified USA 1.1 dump. The PS1 replay
  entered the instant-death animation at the jaw closure. The DSi uses
  the same bone landmarks and active keyframes with simplified contact
  resolution. The game-over flow resumes through the port's notebook
  loader and cycles through the original tips.
- A focused melonDS 1.1 DSi replay over virtual console SD checked that a
  shot blocked by the wheel spent a shell without damaging Split Head.
  Body hits triggered the roar. Two timed shots into the open jaws killed
  the boss and played its collapse. Both meshes and all animation and
  effects for these states come from the verified USA 1.1 dump.
- The normal-difficulty PS1 reference measured body hits of 538–627 and
  an open-jaw hit of 19,008 at the side of the arena. The DSi replay
  measured body hits of 599–610 and jaw hits of 19,040 and 19,360 before
  clamping to remaining health. The port approximates Harry's aim and
  muzzle position and uses a wheel tangent for boss navigation.
- A focused melonDS 1.1 DSi replay over virtual console SD seeded the
  open boiler gate, walked onto the lift and played the full fire
  introduction. The arena arrival matched the PS1 pose. Controls stayed
  locked during the introduction and returned afterward. Contact with
  the central wheel was within 0.02 m of the PS1 replay.
- The descent uses Harry's original animation and the arena uses SU00FF
  geometry, rotating props and the original fire texture. The two events
  follow the sampled 288- and 841-VBlank durations. The DSi uses a reduced
  particle count, alpha blending, simplified point lighting and an eased
  camera handoff. The room loader adds its usual one-second load window.
- The production ROM booted in melonDS 1.1 DSi mode over virtual console
  SD. A focused replay fired six shots, reloaded from reserve, lowered the
  gun and checked dry fire. The original model, grip and upper-body animation
  use locally converted assets. Audio correlation against the PS1 replay
  identified all three samples. Original shot and reload timings guide the
  60 Hz simulation. R readies the one available weapon until inventory is
  ported. Enemy hit detection, auto-aim and muzzle flash remain pending.
- A matched men's restroom replay held the trigger through six shots and a
  partial reload. The PS1 follow-up shots were 34 VBlanks apart. Emulated
  DSi frame submission averaged 33.430 ms over the first 120 intervals.
- Host tests read checkpoint versions SHC1 through SHC4, round-tripped
  ammo in SHC5 and rejected impossible counts. Cold loads in melonDS
  restored the original six rounds from a prior-build save and preserved a
  partially spent magazine from SHC5.
- In melonDS 1.1 DSi mode over virtual console SD, Harry took the ampoule
  and both boxes of shells. A separate replay checked the men's restroom
  door in both directions, the closed stall collision, the open stall
  crossing, and the shotgun reach, pickup and rise. Re-entry preserved the
  open stall and collected shotgun. Both hall door arrival poses matched the
  PS1 replay. A host checkpoint test preserved all four pickup flags and
  rejected a shotgun saved with the stall closed.
- The PS1 restroom scene reached its final hinge angle of −112.5° after
  523 NTSC VBlanks. The DSi event uses that duration and the original hinge
  rates. The hallway and stall cameras use sampled roads and a simplified
  pan. The shotgun pickup uses MAP1_S02 animation frames 903–929.
- The storage and boiler door arrivals use MAP1_S02 positions and sampled
  PS1 camera poses. The valve replay measured 243–246 VBlanks for left
  turns and 267 for the right turn. The DSi port uses a fixed three-VBlank
  motion update and cuts to the sampled valve view. In melonDS 1.1 DSi
  mode over virtual console SD, Harry entered the storage and boiler rooms,
  stopped at the closed gate, matched both PS1 leaf angles after each of
  three valve turns, and walked through the open gate. A host checkpoint
  test round-tripped the open-gate flag.
- The downstairs east stair enclosure and basement approach use MAP1_S02
  door positions and the authored SU01FF stair and floor planes. A focused
  melonDS 1.1 DSi run over virtual console SD matched the PS1 basement
  arrival and return poses and floor heights. The basement wall stop
  differed by one Q12 unit along the direction of travel. The enclosure
  stayed locked from the hall until opened from inside the landing. The
  replay crossed both ways afterward. A host test round-tripped the latch flag.
- In melonDS 1.1 DSi mode over virtual console SD, a focused replay checked
  the classroom locked without the key, then used seeded courtyard-key
  progress and walked through the two rooms. The classroom latch reopened
  from either side. The north and south hall latches opened from inside
  the east hall. Tested arrival poses matched the PS1 replays. Peak geometry was
  444 polygons and 1,634 vertices with zero overflow. A host test
  round-tripped the door flags and rejected a classroom unlock without
  the key pickup.
- The Library Reserve and library use the original MAP1_S03 rooms,
  camera roads, door coordinates and key message. A focused melonDS 1.1
  DSi replay over virtual console SD checked the locked door, key pickup
  and use, and all three arrivals through to the east hall. The library
  table stopped Harry within 2 mm of the PS1 replay. Peak geometry was
  685 polygons and 2,612 vertices with zero overflow on that route.
  The host checkpoint test round-tripped the unlocked-door flag.
- The cat-locker inspection uses MAP1_S03 player clips 55 and 56, the
  original locker geometry, original VAB sounds, and the LOCKER1 close-up.
  A focused melonDS 1.1 DSi replay over virtual console SD reached the
  locker, opened it, dismissed the close-up and reinspected it. The
  first scene reached its close-up transition at VBlank 577, matching
  the PS1 replay. The early rattles and fades are approximated.
  A targeted replay verified that the lighting mask is rebuilt after
  the close-up and both six-pixel borders return to black.
- The checkpoint test read versions 2 and 3, round-tripped the locker
  state in version 4 and rejected an unknown locker flag.
- The Otherworld west classrooms, north and south halls and locker room
  use the original MAP1_S03 geometry, textures and door points. The
  locker room includes the original closed locker leaves. In melonDS
  1.1 DSi mode, the west stair route reached the locker room through
  both classrooms with the original door arrivals. Both locker collision
  stops matched the PS1 stopping depth within one centimetre. The PS1
  replay confirmed that the restroom-side barrier stays closed.
- The original PS1 locker replay measured 731 VBlanks for inspection,
  360 for the body scene and 208 for key pickup with the recorded
  inputs. It verified Library Reserve Key item 69 in inventory. The port
  uses the original camera, door motion, body model and animation. Its
  body scene runs for 360 simulation ticks. Actor lighting and the drop
  sequence still need a direct visual comparison with the PS1 release.
- A focused melonDS 1.1 DSi replay loaded the locker room from virtual
  console SD with the cat locker already open. Walking triggered the
  fall and returned control. Declining left the key available and
  accepting recorded it. A host checkpoint test round-tripped both
  states and rejected flags with missing prerequisites.
- BlocksDS built the TWL ROM with 70 local runtime files. The storage and
  men's restroom streams load their prop models and inspection art from
  the verified USA 1.1 dump. The stall sound uses the original XA track.
- The Otherworld east staircase crossed both ways in melonDS 1.1 in DSi
  mode from the inspector's stair-side landing. Both transition poses
  matched the original PS1 replay. The upstairs broken floor, locker
  bank and west wall stopped Harry within 0.01 m of the PS1 samples.
  The first-floor stair-side door still needs its original latch logic.
- The courtyard now has the original key model, pickup prompt and kneel
  and rise animations from MAP1_S02 event 20. The prop and gutter flow
  appear after the rooftop valve releases the key. Declining returns the
  prop to the gutter. Taking it removes the prop and records the key.
- A focused melonDS 1.1 DSi run over DLDI checked the locked-out pickup
  before the flush, both replies afterward and the cold-load state. A
  second attempt after acceptance left the key hidden. The diagnostic
  scene reached 379 polygons and 1,289 vertices with zero overflow.
- The virtual console SD replay used the room inspector for travel and
  regular controls for the ball pickup, drains and valve. After resuming
  at the courtyard rail, Harry walked to the gutter, declined the key,
  then took it. The uninstrumented production ROM booted a legacy
  infirmary save over virtual SD with the lower LCD black.
- The PS1 replay accepted and declined item 70 from the original
  courtyard trigger. The port uses its original water texture through
  DSi alpha blending. Camera and lighting still differ at the gutter.

## Build and media

- BlocksDS 1.24.0 and Wonderful GCC 16.2.0 build a TWL-only ROM (unit
  code 3) with native 256 × 192 top-screen output. The touch inventory
  uses the lower screen during free play.
- BlocksDS embeds the supplied memory card icon in the launcher banner.
- The converter verifies the USA 1.1 CUE track before extraction.
  The MODE2/2352 BIN is 616,494,480 bytes with SHA-1
  `34278d31d9b9b12b3b5db5e45bcbe548991ecbc7`.
- The BlocksDS filesystem sample and port booted in melonDS 1.1 DSi mode
  with the owner's BIOS, firmware and NAND. The emulator reported 16 MB
  RAM. Virtual console SD and DLDI have both loaded gameplay and the
  room inspector. Console SD and DSpico/Pico-Launcher still need physical
  validation. The 1,480-byte DSpico driver fits the 16 KiB patch area.
  [DSpico driver source](https://github.com/LNH-team/dspico-dldi/tree/8ba45f65690bc40d9279e663e1d89ca806451cc1)

## Frame pacing

PS1 figures are measured buffer changes in Beetle PSX at 59.94 Hz.
Native figures are instrumented scene or display-loop intervals in
melonDS DSi mode. Native simulation uses 16.683 ms steps. Hardware
frame times and I/O timings remain pending.
Beetle PSX reported that the local firmware used for the latest camera
traces differs from its expected SCPH-5501 checksum.

| Scene | PS1 mean interval | DSi emulator mean interval |
| --- | ---: | ---: |
| Piano keyboard | 16.68 ms | 16.715 ms |
| Silver medallion prompt | 33.37 ms | 33.374 ms |
| Upstairs north hall | 34.22 ms | 33.374 ms |
| Normal-school courtyard with Grey Children | 55.06 ms (150 buffer changes) | 33.31 ms (149 submissions, maximum 33.59 ms on the unarmed run) |
| Roof walking | 35.748 ms | 33.368 ms |
| Valve water, unplugged | 33.47 ms | 33.34 ms |
| Valve water, plugged | 50.05 ms | 33.36 ms |
| Classroom key prompt and pickup | 50.05 ms during the prompt (110 intervals) | 33.43 ms over the pickup scene (180 intervals) |
| Otherworld upstairs east stair hall | 33.37 ms (86 intervals) | 33.33 ms (180 intervals, 15.22–33.49 ms) |
| Otherworld upstairs north hall | 33.37 ms (198 intervals) | 33.33 ms (180 intervals, 15.22–33.44 ms) |
| Otherworld library arrival | 46.40 ms (32 buffer changes) | 32.59 ms (20 submissions, 16.71–33.44 ms) |
| Otherworld east classroom arrival | 33.37 ms (44 buffer changes) | 33.42 ms (14 submissions, 16.72–49.97 ms) |
| Otherworld basement stair arrival | 36.79 ms (39 buffer changes) | 33.43 ms (24 submissions, 33.43–33.45 ms) |
| Otherworld boiler arrival | 39.07 ms (38 buffer changes) | 33.42 ms (17 submissions, 16.72–49.97 ms) |
| Otherworld men's restroom, aim and held fire | 33.367 ms (120 buffer changes) | 33.430 ms (120 submissions, 33.247–33.611 ms) |
| Split Head arena, control return and wheel approach | 34.896 ms (120 buffer changes) | 33.291 ms (120 submissions, 16.726–33.438 ms) |
| Split Head arena with active boss | 43.655 ms (120 buffer changes, 33.367–66.733 ms) | 33.279 ms (120 submissions, 16.596–33.581 ms) |
| Split Head arena with shotgun drawn | 45.740 ms (120 buffer changes, 16.683–66.733 ms) | 33.430 ms (120 submissions, 33.275–33.586 ms) |
| Post-boss boiler dialogue | 43.586 ms (511 intervals, 33.367–50.050 ms) | 33.414 ms (first 120 submissions, 31.502–33.434 ms) |
| Church-bell scene, stair landing | 33.367 ms (first 88 intervals) | 33.429 ms (first 88 submissions, 33.323–33.436 ms) |
| Restored school lobby | 44.489 ms (60 buffer changes, 33.367–50.050 ms) | 33.426 ms (60 submissions, 16.723–49.890 ms) |
| Midwich school grounds, arrival and ramp | 38.650 ms (120 buffer changes, 33.367–50.050 ms) | 33.291 ms (120 submissions, 16.704–33.908 ms) |
| Gordon yard | 33.367 ms (95 buffer changes) | 33.377 ms (90 submissions over virtual console SD) |
| Balkan Church after the entrance scene | 36.965 ms (102 intervals, 33.367–50.050 ms) | 33.239 ms (90 submissions over virtual console SD) |
| Dahlia dialogue opening | 50.050 ms (120 intervals) | 16.711 ms (120 submissions, 16.011–17.504 ms over virtual console SD) |
| Orridge Bridge control-room prompt | 73.578 ms (39 intervals, 66.733–83.417 ms) | 16.715 ms (120 submissions, 16.681–16.723 ms over virtual console SD) |

The earlier measurements include camera, collision, poster, alpha and
lighting comparisons, with reproduction notes in the diagnostics worktree.
[Measurement history through the valve](https://github.com/Sanrax/sh1dsi/blob/f5c04815ab68bafa6b084b63f9bffa5f456035d7/docs/PORT_STATUS.md)

## Remaining work

The production build completed a fresh Music Room to infirmary replay in
melonDS 1.1 DSi mode over virtual DLDI and official nightly `068ef39`
over virtual console SD. The replay solved the piano, declined and then
collected one silver medallion, checked the original door and stair
arrival poses, and saved through the notebook menu. A new emulator
process loaded the saved pose, latch, inventory and health on each
storage path. The console SD run then climbed the east stairs, collected
the Chemical in the Equipment Room, used it through the touch inventory
and took the gold medallion. It finished with both medallions and the
Chemical, as in USA 1.1. The runner is on `diagnostics/dsi`.
An extended replay collected a Health Drink and First Aid Kit, cold
loaded a second infirmary slot, and carried both through the chemistry
puzzle. A run from that notebook placed both medallions in the
courtyard with the Grey Children active and reached the basement
at full health. A separate run resumed that emulator state, started
the boiler, crossed the courtyard again and used the tower ladders
to enter the Otherworld. It kept all five items and both medallion
flags. The boiler and basement arrivals matched the USA 1.1 replay.

The roof drains, roof valve and Otherworld boiler valves use seven
facing points extracted from the USA 1.1 map event tables. In melonDS
DSi mode, both key-drain approaches worked, touch Use plugged the
second drain from either side, the valve flushed the key, and both
boiler controls opened the correct menu. The valve sign can be read
again before finding the key and after flushing it, as in USA 1.1.
The normal boiler switch, inside tower-door notice and Otherworld
lobby fan now use the same dispatcher. In melonDS DSi mode the boiler
started only with the Moon placed, reported its running state, and
stayed inactive in the restored room. Both notices were tested.
Manifest version 12 changes the interaction table and keeps the 88
other assets byte-for-byte identical.

The full game is incomplete. The port starts at the school and still needs the
opening, linked campaign progression, enemies and hit detection, remaining cutscenes
and audio, and the remaining save points. School lighting and collision
have targeted PS1 comparisons. Remaining hardware reports include the
2F east stair corner, the Otherworld landing fence, courtyard seam
specks and slight foot clipping at the tower. These still need focused
reproduction. Hardware pacing has yet to be measured.

Campaign expansion is on hold at Orridge Bridge while the engine work is in
progress. Shared inventory tracks quantities separately from whether a world
pickup has been collected.

1. Link the school and tower replays, then continue through the
   Otherworld, Split Head, church and bridge.
2. Route more facing and item triggers from the original map event tables
   through the shared event dispatcher.
3. Verify mixed encounters and measure streaming and notebook writes on
   physical DSi hardware.

Based on the original GPL-3.0 decompilation, Copyright (C) 2026
shdecompilations. [Pinned upstream source](https://github.com/shdecompilations/silent-hill-decomp/tree/ecbb0d8e3881cf2f0cb9fa700f3bb1a74b6d34ce)
