# Verification archive

Historical records through 0fa4a58. Open for targeted reference checks only.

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

---

# Silent Hill DSi — Engine improvement plan

**Goal:** Establish a maintainable, PS1-faithful native engine before extending the campaign beyond Orridge Bridge. Prioritize reusable core gameplay mechanics, inventory and item management, and the original camera system.

**Review baseline:** [master (88d9667)](https://github.com/Sanrax/sh1dsi/commit/88d96679a24b434a5e6175a807640f301f68a4a0), [diagnostics/dsi (b9c1e3a)](https://github.com/Sanrax/sh1dsi/commit/b9c1e3a6ce9dbdbe384b41c71bb0e5457b9321c8). Use the [pinned PS1 decompilation](https://github.com/shdecompilations/silent-hill-decomp/tree/ecbb0d8e3881cf2f0cb9fa700f3bb1a74b6d34ce) and USA 1.1 reference execution for gameplay behavior.

**Development save policy:** Save formats may change freely until the full port is complete. Discard obsolete development saves and regenerate diagnostic fixtures as needed. Prioritize a clean, maintainable current schema.

## 1. Regression baseline and persistent game state — P0

**Files:** `checkpoint.c/.h`, `main.c`, `diagnostics/checkpoint.c`

- Fix the existing host checkpoint test. It fails at line 79 because flag 512 is now valid (`SunPlaced`). Update the fixture for the new schema and test partial writes through its full record length.
- Replace the nearly exhausted SHCD bit packing with an explicitly versioned save schema modeled on upstream `s_Savegame`. Use original event and item identifiers where practical.
- Centralize persistent state for story flags, inventory, health, equipped weapon, ammunition, difficulty, location, puzzle progression and relevant enemy state.
- Remove obsolete save parsers and migration code. Retain A/B generation and checksum recovery for the current format, and reject obsolete saves cleanly.
- Persist the Picture Card door, west-hall latch and completed phone event. Currently these reset on load. Health also resets to full.

**Done when:** Current-format saves load correctly; save/reload preserves gameplay state; interrupted writes retain a valid previous save.

**Verified:** The notebook captures health, equipment,
ammunition, item quantities, ampoule recovery, the Picture Card door, the west-hall latch and
the completed phone call. Version 5 stores separate handgun and shotgun magazines and 45
enemy alive masks indexed by the original overlay and spawn slot. A fresh game initializes
all spawn bits as alive, as in USA 1.1. Earlier development saves are reported as obsolete.
The host fixture checks all 524 partial-write lengths and checksum recovery. In melonDS 1.1
DSi mode, the production ROM loaded a seeded infirmary notebook, overwrote it through virtual
DLDI and cold-loaded the result. It restored every mask, difficulty, health, both magazines,
equipped weapon and school event flags. A seeded courtyard fight wrote a
newly defeated enemy's bit through the infirmary notebook. A cold reload
and courtyard re-entry kept that spawn empty. The continuous infirmary
replay also saved and cold-loaded over virtual console SD in a melonDS
nightly build with the upstream single-sector write fix. Physical SD
writes and the rest of the progression replay remain open.

## 2. Core inventory, item management and controls — P0

**Files:** `pickup.c`, `inspection.c`, `firearm.c`, `player.c`, `main.c`

- Implement an inventory modeled on original items, quantities, acquisition, use, examination, equipping and combination where supported by the PS1 game.
- Implement a simple, touch-enabled inventory on the bottom screen with item selection, use, examination, equipping and quantity display. Keep gameplay rendering on the top screen and preserve original item behavior.
- Separate the touch UI from inventory, player status and map data so the interface can be replaced independently. Defer the polished Silent Hill-themed graphical inventory, status and map screens until the port is further developed.
- Implement health and medical item consumption, weapon selection, ammunition and reloading. Separate acquired items from door and event flags.
- Route existing pickups, key-item puzzles and weapon interactions through common inventory APIs. Preserve original item consumption/retention rules and prompt behavior.
- Implement run, sidestep, quick-turn, map access and camera/search controls using original movement and animation logic. Establish a consistent DSi button mapping based on available buttons and PS1 behavior.

**Done when:** Existing school puzzles can be completed using the touch inventory, healing and equipment work, and the complete existing route remains playable.

**Implemented:** The bottom screen opens a basic inventory in free play. Items show quantities
and can be examined. Medicine and shotgun equip/reload actions were exercised in melonDS DSi
mode. The touch Use action dispatches by item ID and the existing facing triggers. The original
key consumption rules come from the map event code. The pinned USA 1.1 inventory commands
cover context-specific Use and Reload. Running uses the original keyframes
and matches the measured music-room top speed. The overlay data supplies
the authored speed zones. Sidestep and quick turn use the original clips and
had matching speed or closely matching positions in the music-room fixture.
The native paper map uses the original art with floor selection, panning
and Harry's location. Holding L uses the original camera lookup and
look-ahead distances, including the live Split Head distance and height
anchor. In seeded melonDS DSi scenes, touch Use dissolved the hand with
the Chemical, opened the west hall with the Picture Card, and plugged
the roof drain with the Rubber Ball. All three items remained in
inventory, including the ball as confirmed by the USA 1.1 replay.
The continuous replay now starts at the piano, saves and cold-loads
at the infirmary, then returns upstairs for the Chemical. It uses the
Chemical through the bottom-screen inventory and collects the gold
medallion. Both medallions and the Chemical remain in inventory, in
agreement with USA 1.1. The run also acquired a Health Drink and a
First Aid Kit, saved them in a second notebook slot, and kept both
through a cold load and the chemistry puzzle. A replay from that
stocked notebook continued through the Chemistry Lab to the courtyard,
placed both medallions with the Grey Children active, and reached the
basement stairs at full health with all five items. A separate run resumed
that emulator state, started the boiler, returned through the courtyard
and crossed the tower passage into the Otherworld. The continuous replay
still needs to link these segments and cover the rest of the route.

## 3. Original camera system — P0

**Files:** `player.c`, `tools/room.py`, `diagnostics/ps1_reference.c`

- Extract original `VC_ROAD_DATA` definitions from map overlays and port the upstream camera road evaluator (`vcWork` and related logic) into a dedicated camera module.
- Implement original road selection, priority, switching boundaries, watch targets, exclusion areas, interpolation and character framing.
- Integrate doors, stairs, scripted scenes and free movement through the same camera interface.
- Replace sampled `doorViews[]`, room-specific chase roads and ad hoc corrections incrementally after verifying equivalent behavior.
- Keep DSi projection, near-plane and aspect adjustments centralized. Preserve genuine authored scripted camera poses.

**Done when:** Existing rooms and new rooms can use extracted camera data with minimal custom code. Compare camera and watch coordinates, switching boundaries, stationary turning, arrival framing and smoothing against PS1 traces in both traversal directions.

**Verified:** The converter extracts all eight overlays used by the route.
The shared road selector matched 7,353 sampled USA 1.1 VBlanks and 12
switches across five replays. For the music room's stationary road, the
eye position matched in 1,020 samples and the largest watch-coordinate
difference was 47 Q12 units (0.012 m). The same road ran in melonDS DSi
mode through stationary turning, walking and a switch to the adjacent
road. The two music-room roads use the original eye acceleration and
damping rules, with 89 PS1 updates agreeing within 2 Q12 units per
axis. Native traversal exercised smoothing in both directions. Chemistry
Lab uses the same evaluator with the original warp flags. Two PS1
replays matched the selected road and horizontal eye position across
864 samples. The maximum vertical error was 2 Q12 units. Both switches
also ran in melonDS DSi mode. Upper North Hall now uses the general
chase bounds, exclusion radius and eye interpolation. Across 350 PS1
camera updates, the maximum eye error was 22 Q12 units (0.0054 m).
The doorway handoff, walking, backtracking and stationary turning ran
in melonDS DSi mode. The three migrated rooms also use the original
look-angle acceleration, braking and character framing. Across 120
PS1 updates driven by the recorded eye and watch targets, yaw matched
and pitch differed by at most one Q12 angle unit. The enemy-aware search
target matched 56 PS1 samples with Split Head active. The search and
return to the arena view ran in melonDS DSi mode. The Equipment
Room's fixed-angle roads now use their original bounds, pitch, yaw
and height curves. In 226 camera updates across two USA 1.1 replays,
the road switch matched in both directions and the maximum eye error
was 50 Q12 units (0.012 m). The fixed watch vector matched in settled
snapshots. Walking through the overlap both ways, turning in place
and pressing search ran in melonDS DSi mode from a seeded aisle pose.
The Equipment Room arrival now uses the same evaluator. The first
eye position matched USA 1.1 and the maximum eye error over the next
87 updates was 26 Q12 units (0.0063 m). The destination spawn, walking
and the return door to Upper North Hall ran in melonDS DSi mode.
The music-room doorway also uses the fixed-angle evaluator. The fixed
watch vector matched USA 1.1, and the eye stayed within 51 Q12 units
(0.012 m) across 183 updates in two arrival replays. The production ROM
left through the corridor and returned in melonDS DSi mode, then eased
from the fixed doorway view into the chase view as Harry walked in.
The three arrivals in Upper North Hall use the original rail position,
distance and turn limits, and watch blend. Across 175 USA 1.1 rail
updates the target matched and the eye stayed within 6 Q12 units.
The hall chase retained the rail's motion on release. Two handoffs
and 595 chase updates stayed within 69 Q12 units. In melonDS DSi mode
the East Corridor and Chemistry Lab rails released as Harry walked
clear, and the Equipment Room rail released when he turned after
walking partway in.
The East Corridor return uses the same rail in the reverse direction.
The USA 1.1 target matched across 58 rail updates. The eye stayed
within 5 Q12 units on the rail and 6 over 32 chase updates. The two-way
door replay in melonDS DSi mode exercised both rails and the walk
back into the East Corridor chase road.
The normal-school North Hall now uses the MAP1_S00 rail and
chase road. In the USA 1.1 North Hall replay, the target matched
in 70 rail updates and the eye stayed within 4 Q12 units. The
largest eye error after release was 68 Q12 units over 80 updates.
In melonDS DSi mode, the first eye position matched USA 1.1 exactly.
Walking in, turning to release the rail and returning to the
courtyard all ran through the normal room transitions.
Both normal-school courtyard entrances now use the same rail and
the original MAP1_S00 chase road. Over 147 USA 1.1 rail updates
the target matched and the eye stayed within 6 Q12 units. Across
116 chase updates, including the south-side turn, the eye stayed
within 16 Q12 units after the trace excluded incomplete VBlank
samples. Both rails released into chase in melonDS DSi mode and all
four door directions ran with the original courtyard encounter active.
South Hall uses the same rail and chase evaluator. The PS1 targets
matched over 277 rail updates, and the eye stayed within 7 Q12 units
on the rail and 46 across 125 chase updates. The three normal-school
arrivals matched their original eye positions in melonDS DSi mode.
The infirmary and lobby arrivals in a post-boss replay selected
the restored MAP1_S06 road. The shared rail now blends the animated
head pose at close range and applies the original aim speed and roll.
Across 634 blended USA 1.1 updates, the largest watch-target error
was 279 Q12 units (0.068 m), down from 931 near the infirmary door.
Pitch and yaw stayed within 3 Q12 angle units and roll within 2.
The close turn at the infirmary door used the animation and tracked
roll in melonDS DSi mode while the rail remained active.

Otherworld North Hall and the lobby use the MAP1_S02 rails and
chase roads. Room descriptors opt into the shared chase evaluator.
The storage-room descriptor now identifies MAP1_S02, which lets
its return door select the authored North Hall rail. Six USA 1.1
replays covered all five hall arrivals and the lobby arrival.
Rail targets matched across 666 updates. The maximum eye error
was 6 Q12 units on the rails and 69 across 255 chase updates.
In melonDS DSi mode, all five hall arrivals and the lobby arrival
matched the starting PS1 eye positions. The hall and lobby rails
released into chase and all five doors also worked in reverse.

The Otherworld courtyard uses the same road after the intro and on
return from North Hall. Both flashlight states matched the PS1 rail
target across 147 updates. The largest eye error was 3 Q12 units on the
rail and 7 across 20 chase updates. Skipping the intro matched the
initial PS1 eye and stayed within 2 Q12 units across 48 updates. The
full intro now advances the authored camera targets and carries eye
velocity and look state into the chase road. With USA 1.1 update
intervals, the host replay ended the scripted pan within 1 Q12 eye
unit. Across 131 chase updates, it started within 2 units and peaked
at 140 units (0.034 m). In melonDS 1.1 DSi mode, the live camera
handed off within 12 Q12 eye units. The full intro and the skip both
returned to road 54 and accepted walking input.

The Otherworld side hall and storage room use the original doorway
initialization without a rail. The shared loader now distinguishes
authored arrivals that start directly on a road from transitions
without a matching record. For the three arrivals in USA 1.1, the
initial eye positions differed by at most 3 Q12 units. The maximum
eye error across 521 subsequent camera updates was 53 Q12 units
(0.013 m). In melonDS DSi mode, all three arrivals had the expected
road and spawn. Walking and returning through each door passed.

The Otherworld ground-floor east and west halls now use the shared
camera. The two teachers' rooms use their original ground-floor
overlay, so their return doors resolve the west-hall rails. The
12 USA 1.1 rail arrivals matched the target across 1,069 updates.
The largest eye error was 5 Q12 units on the rails and 21 across
1,256 chase updates, including the east-hall barrier approach.
The direct return through the east stair door stayed within 17 Q12
units over 100 updates. The west stair return used the shared
arrival evaluator with a PS1 eye error of 19 Q12 units over 46
updates when replayed at the reference frame intervals.
Seeded melonDS DSi runs checked all 14 hall arrivals. The 12 rail
eyes matched USA 1.1, and the east door's direct arrival was within
2 Q12 units. The first west-stair eye differed by 126 Q12 units
(0.031 m) with the DSi's fixed initial step. The east side-hall rail
released into chase, and the side door, enclosure door and west
stair all passed in the reverse direction.

The enclosed east stair landing uses the MAP1_S02 chase road.
The same arrival path handles the enclosure door and both stair
returns. Across 216 USA 1.1 updates after the two stair arrivals,
the starting eye matched and the maximum eye error was 37 Q12 units
at the reference frame intervals. In melonDS DSi mode, the enclosure
door and both stair routes passed in both directions. Initial eye
errors were 1 Q12 unit at the door, 126 after descending from upstairs
and 106 after climbing from the basement. In a matched 30-interval
walk, mean rendering intervals before and after migration were
33.475 ms and 33.483 ms in melonDS DSi mode.

All four upstairs Otherworld halls use the MAP1_S03 camera data.
In 20 USA 1.1 doorway replays, the road selector matched the
initial road and the rail targets matched across 2,016 updates.
The largest eye error was 7 Q12 units on the rails and 17 across
1,061 chase updates. The three stair arrivals matched the starting
eye at the reference frame intervals. The maximum eye error across
252 subsequent updates was 27 Q12 units.
In seeded melonDS DSi runs all 20 doorway eyes matched USA 1.1.
The library return rail released into chase and the reverse
door worked. All three stair routes worked in both directions.
The largest initial stair eye difference was 127 Q12 units (0.031 m)
at the roof return with the DSi's fixed initial step.
At the two broken-floor barriers, Harry stopped within 25 Q12 units
of the PS1 positions and the settled camera eyes stayed within 40.

The six Otherworld classrooms, Library Reserve and Library use the
shared chase evaluator. The 21 USA 1.1 doorway replays selected the
same initial road with a maximum eye difference of 9 Q12 units.
Across 2,984 camera updates, the maximum eye difference was 44 Q12
units. The watch comparison stayed within 54 Q12 units using the
recorded PS1 eye positions. Starting just before the Library Reserve
road change, the selector matched and the eye stayed within 7 Q12
units across 85 updates. In melonDS DSi mode all 21 arrivals selected
the original road and the initial eye stayed within 9 Q12 units.
The Library Reserve road change also ran in melonDS. A linked replay
walked from the upstairs north hall through both libraries to the
upstairs east hall and entered its rail.

The Otherworld south hall, reception and teachers' rooms use the
MAP1_S02 camera. The eight direct arrivals matched their original
roads with a maximum initial eye error of 3 Q12 units. Across 1,416
complete chase updates the eye stayed within 70 Q12 units (0.017 m), and the
watch target stayed within 59 Q12 units using the PS1 eye positions.
The east entrance to the south hall matched the rail target across
92 updates. Its eye stayed within 4 Q12 units on the rail and 6
after release. In melonDS DSi mode the nine arrivals stayed within
3 Q12 units. The south-hall rail released into chase and its east
door worked in both directions.

The phone and Picture Card insertion now resume the shared road
using the scene eye and the last automatic heading. The card scene
also eases out the original cutscene border's framing offset.
Across the USA 1.1 phone completion, phone skip and card insertion
traces, the first eye stayed within 15 Q12 units. It stayed within
15 Q12 units over the next 167 complete updates. Seeded melonDS DSi replays
completed and skipped the phone call, matched the original initial
eye within 15 Q12 units and walked under the shared camera. The touch
inventory opened the card door, retained the card and crossed onto
the west-hall rail.

The roof and roof stairs use the shared MAP1_S03 camera. Across
1,220 complete USA 1.1 chase updates in the long round trip, the
road selector matched both sets of switches and the maximum eye
error was 40 Q12 units. The watch target stayed within 61 Q12
units using the PS1 eye. The two valve replays use the shared
return from the authored view. The first eye error was 2 Q12 units
and the eye stayed within 16 over 92 updates with and without the
ball in the drain. The seeded melonDS DSi round trip crossed the
stair and roof door both ways and switched between roof roads 60
and 61. The initial eye stayed within 128 Q12 units (0.031 m) at
the DSi's fixed first camera interval. Both valve outcomes ran
in melonDS DSi mode, with an initial eye error of 3 Q12 units
and normal walking after the scene. A matched walk in the teachers'
room averaged 33.430 ms per render submission before and after the
ground-floor migration in melonDS DSi mode.

The Otherworld basement stair and storage room now use MAP1_S02.
The straight storage entrance and descent from the east landing
matched the first USA 1.1 eye and stayed within 30 Q12 units
over 237 updates. The storage and boiler doors into the stair
enclosure matched the rail targets across 193 updates. The largest
eye difference was 6 Q12 units on the rails and 10 after release.
In seeded melonDS DSi replays the three doorway eyes matched
exactly. Both rails released into chase, the storage door worked
in both directions, and the stair round trip completed. The
fixed initial DSi camera step put the descent eye within 128 Q12
units (0.031 m) of the recorded first eye.

The Otherworld boiler room uses MAP1_S02 roads 67 to 69. The gate
interaction moves the shared eye toward the authored position at
the original 20 Hz scene cadence. The road continues to supply
the aim, and the camera retains its motion when the menu closes.
Across 559 USA 1.1 updates, including 302 manual eye updates,
two returns to the road and four switches, the eye stayed within
16 Q12 units (0.004 m). The first eye and the fixed watch offsets
matched. In melonDS DSi mode the first eye matched on entry, the
camera eased out of both interactions, and the open gate could
be crossed both ways before returning to the basement rail.

Both women's restrooms use fixed-angle roads 39 and 40 from their
own MAP1_S02 and MAP1_S03 overlays. The USA 1.1 aisle replays
matched both road switches in each overlay, with matching eye and
watch offsets. In melonDS DSi mode the four linked crossings from
the west halls worked in sequence. Both fixed road eyes matched
while walking around each partition, and the camera selected the
original rails on return to both halls.

The men's restroom uses MAP1_S02 chase road 35 and fixed-angle
road 36 inside the stall. The USA 1.1 entry eye matched and
stayed within 7 Q12 units over 61 chase updates. The stall scene
hands its eye and the letterbox framing offset back to the road.
The PS1 return and both subsequent road switches stayed within
6 Q12 eye units across 95 updates. In melonDS DSi mode the entry
eye was within 2 Q12 units, and the first eye after the scene
matched. The replay took the shotgun with six loaded shells and
carried it back through the west-hall rail.

The locker room uses MAP1_S03 roads 52 and 53. The shared camera
also handles the authored aisle shots, including the moving targets
and the warp back to the automatic road. Across 1,082 USA 1.1
updates in the unopened, post-inspection and post-body replays,
the largest eye difference was 5 Q12 units. The target and manual
watch coordinates matched, and aim stayed within 13 Q12 angle
units. In seeded melonDS DSi runs, the entry eye matched and
walking crossed both sides of the unopened aisle, both roads and
the return rail. Completing and skipping the inspection both
restored the waiting shot and then the moving camera after the
body scene. The full replay collected the Library Reserve Key
and returned to the upper south hall. A seeded locker walk in
melonDS DSi mode averaged 33.408 ms before the migration and
33.429 ms after it over 30 render intervals per build. The
ranges were 33.245–33.504 ms and 33.289–33.508 ms.

The normal-school East Corridor uses MAP1_S01 road 16 on both
doorways and the ground-floor stair arrival. The School Corridor
rail replay covered 101 rail updates and 257 chase updates from
USA 1.1, with maximum eye differences of 5 and 48 Q12 units.
The stair warp matched the original eye in the host comparison,
and the 60-update replay stayed within 14 Q12 eye units.
In melonDS 1.1 DSi mode the School Corridor doorway eye matched
and released into chase. The climbing eye was within 92 Q12
units, and both return crossings worked.

The infirmary uses the three point-constrained roads from
MAP1_S00 and MAP1_S06. Eight USA 1.1 walks crossed the entrance,
desk and cabinet boundaries in both directions. Across 363
updates the eye stayed within 15 Q12 units and the watch target
within 62. In the production ROM in melonDS 1.1 DSi mode, loading
the notebook restored the desk camera, walking reached the cabinet
and entrance roads, and the South Hall round trip matched the
original arrival eye in both overlays.

The ground-floor landing uses road 8 before and after the boss.
Both USA 1.1 door rails from the South Hall stayed within 5 Q12
eye units over 202 updates. The stair warps matched in the host
comparison. The maximum eye difference over the two stair walks
was 81 Q12 units across 250 updates. The church bell scene keeps
its authored shot and warps back to the shared road after a full
viewing or skip. Across 260 reference updates after those two
returns, the largest eye difference was 24 Q12 units. In melonDS
1.1 DSi mode the South Hall doorway eye matched USA 1.1 and the
rail released into chase before the return crossing. The two stair
eyes stayed within 126 Q12 units, and both bell returns stayed
within 23 Q12 units and restored movement.

The normal-school basement stair uses road 60 in MAP1_S00 and
MAP1_S06. The boiler doorway rail matched the USA 1.1 eye within
5 Q12 units over 204 updates and stayed within 3 across 108
chase updates. Four ramp walks stayed within 82 Q12 eye units
over 752 updates. In melonDS 1.1 DSi mode, both flights between
the basement and ground floor used the authored camera, with
initial eye differences of at most 127 Q12 units. Both boiler
doorway eyes matched, and both rails released into chase before
the return door. All stair exits now use the shared arrival
routine with their original arrival poses.

The normal-school boiler room uses MAP1_S00 and MAP1_S06 roads 61
and 62. From the basement door, 306 USA 1.1 updates stayed
within 31 Q12 eye units. The post-boss scene keeps its final eye
and aim as the camera moves back to road 62. The full and skipped
USA 1.1 returns stayed within 38 Q12 eye units over 261 updates,
and their initial eye differed by one Q12 unit in the host
comparison. In melonDS 1.1 DSi mode, both scene paths produced
the same first gameplay eye and restored movement. Both boiler
doorways stayed within 33 Q12 units of the original first eye.
The normal boiler switch set its power flag, and both return
doors used the basement rail.

The normal upstairs School Corridor uses MAP1_S01 road 18.
The two USA 1.1 replays from the Music Room stayed within
43 Q12 eye units over 593 updates. The stationary turn stayed
within 79 Q12 eye units over 69 updates. Returning from East
Corridor used the original rail. Over 89 rail updates and 48
chase updates, the largest eye differences were 4 and 6 Q12
units. In melonDS 1.1 DSi mode, the first eyes differed by at
most 2 Q12 units. Both round trips and the rail release used
the original doorway triggers.

The restored lobby uses roads 12 and 13 from MAP1_S06. The
street entrances matched the USA 1.1 eyes across 108 updates.
The South Hall arrival stayed within 20 Q12 eye units over
81 updates. Two walks across the road boundary stayed within
23 Q12 eye units over 199 updates. In melonDS 1.1 DSi mode,
both street entrance eyes matched and the South Hall eye was
within 20 Q12 units. The hall walk switched to road 12 and
back to 13 on return. All three round trips used their
original door triggers, and the sampled door view table is gone.

Both clock towers use the MAP1_S00 fixed roads. The shared
projection keeps the roll stable for near-vertical views.
The eye and watch coordinates matched 1,906 USA 1.1 samples
in the main tower and 413 in the far tower. Rendered pitch
and yaw stayed within two Q12 angle units. In melonDS 1.1 DSi
mode, the courtyard entrance and both ladder ascents matched
the original eyes, and both hatches reached their passage
landings.

The passage uses MAP1_S00 roads 50 and 51, with the original
ladder shots retained. Both USA 1.1 handoffs from the ladders
matched in the host comparison, and 474 following updates
stayed within 17 Q12 eye units. In a linked melonDS 1.1 DSi
replay, the full main-tower descent matched the first eye.
The far-tower ascent selected road 53, and skipping the far
descent reached road 51 within 7 Q12 eye units. Walking in
both directions switched the roads and kept control.

The Split Head fight uses MAP1_S05 road 70. Finishing the
fire introduction continues from the last scripted eye.
Skipping it warps to the original chase eye. In melonDS 1.1
DSi mode, the first eye matched on completion and differed
by 6 Q12 units on skip. Both handoffs ease the projection
from 376 to 224. The host comparison stayed within 19 Q12
eye units over 279 USA 1.1 updates. Search targets after
turning matched all 69 comparable USA 1.1 samples.
In a seeded melonDS fight, a final shotgun hit triggered
the victory fade, Alessa movie and boiler-room wake-up.
Movement resumed on road 62.

Gordon's house uses the MAP2_S00 camera roads. The yard
entrance starts on road 89 and the east entrance starts on
fixed road 85. Four USA 1.1 comparisons covered arrivals,
walking and road changes across the seam. Across 320
updates the largest eye difference was 10 Q12 units.
In melonDS 1.1 DSi mode, both entrance eyes matched and
Harry crossed the hall and used both doors in both directions.

The Old Town streets and Gordon yard use MAP2_S00 camera
roads. The wide-road chase uses the original distance bands,
and flagged roads limit the height of the watch target using
the viewport angle. Both school exits start on road 36,
the alley gate uses fixed road 21, and the yard switches
between roads 91 and 92. Both school exit eyes matched USA 1.1,
and the largest difference over 332 following updates was
44 Q12 units. Both yard entrance eyes matched across 136
walk and turn samples. In melonDS 1.1 DSi mode, both
school doors worked for the trip out and back. The yard
switched roads during a walk through both doors and back.
Bloch Street kept the camera active across sectors 17 and 18
in both directions. The selector found a road at all 39,854
sampled floor positions across the 21 outdoor sectors.

The stair-side Orridge Bridge control room uses MAP2_S00
roads 95 and 94. The USA 1.1 doorway eye matched and the
maximum eye difference over 120 updates was 25 Q12 units
while walking to the panel and back. In melonDS 1.1 DSi
mode, the panel used the fixed road while Harry powered
and lowered the drawbridge. Harry walked back to the
door and returned to Bloch Street with the span down.

Balkan Church uses MAP2_S01 roads 9, 8 and 7 for the
entrance, aisle and altar approach. Finishing or skipping
Dahlia's dialogue warps from the last CHRC camera to the
same first gameplay eye. The host comparison matched that
eye in both USA 1.1 traces and stayed within 42 Q12 units
across 237 following updates. The original altar close-up
activates and releases during simulation. The return eye
matched USA 1.1, with a maximum difference of 12 Q12 units
over the next 34 updates.
Both dialogue paths matched the original handoff in
melonDS 1.1 DSi mode. The authored altar shot stayed in
place through both pickups. A focused replay of the
authored exit matched the first eye on Bloch Street
road 6 and continued north.

The Music Room, Chemistry Lab and Equipment Room now use the common
road evaluator from the first frame. The Music Room's New Game shot
starts on road 37. Both lab roads and the two equipment aisle roads
switched in both directions in melonDS 1.1 DSi mode. The three rooms'
entrances and exits ran through their regular doorway triggers. The
largest entrance-eye difference was 2 Q12 units. Across the focused
USA 1.1 comparisons, the largest eye differences were 5 Q12 units
over 44 lab updates and 8 Q12 units over 224 equipment aisle updates.
The lab's authored statue shot returns through the shared scene
handoff. Finishing and skipping the pour both restored the original
road 20 eye, with pitch and yaw within 2 Q12 angle units in melonDS.

The old doorway and chase camera paths are removed. The shared
evaluator activated a road for all 238 audited arrivals, including
112 rail starts. The two unmatched pre-boss school exits were
omitted from the comparison because gameplay blocks them. MAP1_S06
point 5 now uses the original broken-door trigger in restored South
Hall. The normal-school courtyard still connects both ways before
Split Head. melonDS 1.1 DSi replays verified the pre-boss round trip
and the restored-South-Hall notice. The East Corridor stairs, three
Midwich room entrances and exits, and the skipped statue handoff
also passed after the camera cleanup.

## 4. Map, event and asset architecture — P1

**Files:** `main.c`, `room.c/.h`, `collision.c`, `tools/prepare_assets.py`, `tools/room.py`, `Makefile`

The converter stores the destination point's heading and
placement rule alongside the camera rail flag for 247
transitions. The room loader distinguishes interaction edges
from arrival points, including both school street entrances.
A 240-case ARM9 audit in melonDS DSi mode matched the existing
door spawn coordinates and headings before and after the boss.
Six combinations kept their fallback because the current door
and overlay data supplied no matching transition. The current package
uses manifest version 12. Regenerate the local assets with
`tools/prepare_assets.py` when updating an older package.

- Introduce map-aware location IDs and room descriptors for asset paths, doors, latches, camera roads, events, audio, lighting, dynamic collision and visibility conditions.
- Extract original door/trigger metadata where possible. Replace growing room-specific conditional chains with map data and reusable behavior.
- Move event orchestration out of the main loop into a shared lifecycle for start, update, draw, completion and cancellation, including control locks and resource ownership.
- Consolidate generated asset schemas and use a shared versioned manifest for conversion, packaging and runtime loading. Detect stale or partially converted installations at boot.

The converter now reads the original map-point and area-event tables
for the eight route overlays. It emits 247 directed transitions between
those overlays, including 99 with the original camera-rail flag. The
hall's migrated arrivals and the East Corridor return use the source and
destination map points to resolve that flag. The regenerated package passed the native hall
arrival replay and the boot manifest checks. Room links and most other
event conditions still use the existing runtime tables.

The transition file now also carries the original `SFX_PAIRS`
index. All 247 records retained their coordinates, heading and
rail flags. Ordinary doors use the extracted pair, including
cases where similar doors in different overlays have different
sounds. In melonDS 1.1 DSi mode, input-driven transitions chose
all nine converted pairs at the expected opening and closing
points. The stair traversal stayed silent. After Split Head, the South
Hall approach to the courtyard uses the USA 1.1 broken-door event.

Directed door records now carry lock flags, the side that can
unlatch, and keys accepted at the threshold. Room descriptors
gate the lobby and school grounds until Split Head. The existing
notices and save flags still drive the door flow, including the
two independent school exits and the school's closure after
Gordon's door is opened. In melonDS 1.1 DSi mode, the original
and restored stair latches, Otherworld west and east latches,
library, both school exits and Gordon key path completed. Using
the classroom key on the touch screen consumed one key, opened
the classroom door and allowed passage. The tested locked-side
approaches left their flags and rooms intact.

Room descriptors also select local resources and entry scenes.
The same church and drawbridge loaders serve door arrivals and
notebook starts. Cross-room scene rules identify the far-tower
entry to the Otherworld and the restored basement stair arrival
that starts the church bell. In melonDS 1.1 DSi mode, normal
transitions loaded and unloaded the phone, returned control after
the Otherworld and Split Head intros, and marked the church after
the bell. First entry to the church played the movie and started
Dahlia's dialogue. The church and bridge loaded correctly from
both a seeded notebook state and their regular doorways.

- Remove obsolete generated-asset readers once regeneration and compatibility are verified.

The room loader now accepts the formats emitted by the current
converter. A fresh USA 1.1 conversion produced the same manifest
for all 88 assets. The audit included the shared restroom and east
hall assets, the restored boiler variant, and both sector payload
formats. In melonDS 1.1 DSi mode, 57 room loads passed, including
all 25 sector payloads. New Game, the lab round trip and skipping
the statue pour also ran with the regenerated package.

**Done when:** Adding a typical room or event primarily involves map data and its own implementation, with minimal edits to shared runtime files.

**Implemented:** Room descriptors own asset names and PS1 overlay IDs.
The same descriptors select the restored school overlay and the restored
boiler-room asset after Split Head. The converter, packager and runtime
use a shared versioned asset manifest. The packager verifies checksums
and boot checks file sizes and headers. A shared event dispatcher
handles active scene updates, overlays, control locks and completion
effects. The arena introduction, church-bell map and Dahlia dialogue
were exercised in melonDS DSi mode. The piano loader accepts the
current converter format and rejects its legacy headers.

The field dispatcher releases scene resources before Game Over opens
the notebook loader. Cancellation clears control locks, closes audio
streams and restores temporary video state without invoking a scene's
normal completion logic. In melonDS 1.1 DSi mode, forced interruptions
stopped the phone voices, restored Bank D after the church map, and
stopped both bridge motor channels. Harry stayed in place during each
interruption. The bridge kept its powered flag and the incomplete
lowering did not set the lowered flag. All three returned to the Music
Room on restart. A fatal courtyard attack took the same Game Over path
and loaded the version 5 infirmary notebook with its saved health. The
notebook file remained byte-for-byte intact.

The field dispatcher also prepares room-event resources, starts scenes
after Harry reaches the authored arrival pose, and owns the church
scene flags through the shared save capture and restore. The same room
presentation path serves notebook starts and door arrivals. Most
player-triggered interactions still call their event modules directly.
The roof drains, roof valve and both Otherworld boiler valves now start
through the field event dispatcher. The converter extracts their seven
facing edges and verifies the matching button and item events in the
original map tables. The existing puzzle flags still govern availability.
In melonDS DSi mode, both sides of the key drain opened the inspection,
both sides of the second drain accepted the Rubber Ball through the
touch inventory, and the valve flushed the key. Both boiler controls
opened the menu for the corresponding valve. Facing away and attempting
to plug an occupied drain left the events and flags intact.
The full version 11 conversion reproduced all 88 existing assets byte
for byte and added `interactions.dat`.
USA 1.1 reopens the valve sign before the key is found and after it is
flushed. Both DSi cases now return to the sign and keep the stored
puzzle flags intact. The native tests read it twice in each state.
The normal boiler switch, inside tower-door notice and Otherworld
lobby fan also use extracted facing points. USA 1.1 powered the
boiler with the Moon in place and returned upstairs. The DSi tests
covered the unpowered response, successful startup, running notice
and inactive restored boiler. The tower and fan notices opened and
dismissed. Facing away left all three events inactive. The version
12 conversion kept the 88 other assets byte-for-byte identical.
The DSi arrival replays verified that the church film flag was set before
Dahlia began and that the dialogue flag was set when control returned.
A separate run placed Harry at the church notebook after that scene,
saved through the normal menu, and cold-loaded the version 5 record
from virtual DLDI. Both flags and the notebook pose were restored.

## 5. Shared actor, enemy and combat systems — P1

**Files:** `player.c`, `split_head.c`, `firearm.c`, `dahlia.c`

- Reuse skeletal hierarchy, animation and mesh submission code across Harry, enemies and NPCs where their formats permit.
- Implement shared actor and enemy lifecycle, movement, damage, targeting, attack windows, hit detection, reactions and weapon handling based on upstream game logic.
- Route Split Head and shotgun behavior through these systems while retaining the boss-specific state machine.
- Add missing effects and representative existing-area enemy encounters to validate the shared systems.

**Done when:** Multiple weapons and enemy types can use common mechanics, and existing Split Head behavior remains consistent with the measured PS1 reference.

**Implemented:** Harry and Split Head use the same fixed-point skeletal
interpolation and hierarchy. Split Head and Dahlia share mesh submission.
Harry retains packed DMA submission. The host pose fixture covers parent
transforms and weapon layering. The Split Head and Dahlia scenes ran in
melonDS DSi mode. Split Head uses the shared firearm evaluator for aim,
pellet spread, hit tests and damage. Harry and Split Head share the
health update. The boss still supplies its animated hit cylinder and
attack phases. The shared evaluator matched the previous damage and
RNG sequence across 10,000 host cases. Separate melonDS DSi replays
exercised wheel obstruction, body damage, open-jaw damage and collapse.
The handgun and shotgun now share equipment, magazine, reload, animation,
sound and shot dispatch code. The handgun uses the original model, clips
and sounds. In a seeded USA 1.1 replay it topped up to 15 rounds on aim,
fired at 32-VBlank intervals during sustained fire and reloaded the last
five reserve rounds. The host replay reproduced the 20 shots and empty
clicks. The first shot and reload completed one VBlank earlier. Shotgun
behavior matched the previous controller across 51,200 compared ticks.
The touch equip, switch and reload controls, handgun firing and a Split
Head body hit passed in seeded melonDS DSi replays. Handgun acquisition
belongs to the original café event.

Split Head uses a shared mesh and animation loader. The loader supports
the original per-rig translation scale. The host decoded and skinned all
507 Grey Child keyframes from USA 1.1 and rejected malformed assets
while preserving the active model. Original MAP1_S00 slots 2 and 3 now
spawn Grey Children in the normal courtyard. They use the shared actor
and firearm paths with the original walk, swipe, grab and damage clips.
USA 1.1 and melonDS DSi replays agreed on the active slots for Normal,
Easy, Hard and a cleared spawn. The Hard actors had 600 HP. The native
replays exercised pursuit, grab damage and escape, handgun hits, and
defeat across a notebook restart. An unarmed replay ran through the
courtyard to the north hall and back. Grey Child wall and body contact
use the offset outer cylinder from the original collision keys. Gunfire
uses the smaller inner cylinder and its authored height. Both shapes
blend with the active pose. The host matched ten collision fields in
1,866 USA 1.1 samples using the recorded animation time and rotation.
Ten captures taken during a shape update were checked against the
adjacent samples. In melonDS DSi mode, walking used the original
radii and the leg hold disabled projectile hits until release. Four
handgun hits in a seeded courtyard fight defeated the remaining actor
and the notebook preserved its spawn bit through a cold boot. The
unarmed run and return door passed with collision key unloading and
reloading. The Split Head wheel still blocked the opening shotgun
shot. The swipe and leg grab use the original reach, hit windows
and four-step melee sweep. The swipe aims from the knife bone and
opens its damage window relative to the stride-dependent start key.
The host matched contact flags in 23 USA 1.1 samples from six
courtyard replays. The blade aim stayed within two Q12 angle units.
In melonDS DSi mode, the grab landed, a swipe with a two-key offset
damaged Harry, and he escaped. Manifest version 10 adds both IPD
endpoint heights to each of the courtyard's 119 wall edges. The
movement solver uses the actor's body height, and sight, melee and
firearm queries compare the ray height at the wall crossing. The
rest of the courtyard payload matched the previous conversion.
Frame-by-frame enemy movement and reaction comparisons remain open.
The four original Grey Child voice cues
use the MAP1_S00 bank. The scheduler uses the original delays
and priorities, and the shared mixer uses the camera and player distances
for attenuation. melonDS DSi channel captures matched all four playback
rates derived from the USA 1.1 SPU pitch. Stereo uses DSi pan quantization
and the port's current camera.

The shared encounter loader now owns spawn slots, difficulty
eligibility, activation distance and persistent defeat flags.
Grey Child animation, AI, collision poses and audio live in
`enemy_stalker.c`. Focused melonDS 1.1 DSi runs checked Normal,
Easy, Hard and a previously defeated slot. The normal run went
through grab damage and escape. Four handgun hits cleared the
other authored slot, and neither slot respawned after the South
Hall round trip. The USA 1.1 host comparisons matched 1,866
collision samples and 23 attack samples.

The encounter layer now selects the nearest eligible target for a
shot and the nearest living enemy for camera focus. Species provide
their own hit shapes, look points and damage reactions. The courtyard
replay still took four handgun hits to defeat the remaining Grey
Child. It also confirmed grab damage, escape and defeat persistence
after the South Hall round trip.

A room can declare up to three species assets for a combined six
actors. The encounter layer runs actors in original map-spawn order,
shares one grab owner, and clears successfully loaded species if a
later file fails validation. The existing courtyard asset and save
schema still apply. A melonDS 1.1 DSi fixture rendered Grey Children
with two synthetic species and hit the nearest probe with one shot.

## 6. Resource management and world streaming — P1

**Files:** `room.c`, `tools/old_town.py`, rendering and audio modules

- Centralize VRAM/palette region definitions and validate upload bounds. Existing offsets are scattered across feature modules.
- Introduce audio channel ownership and ensure playback is stopped before backing buffers are released. Load area-specific banks and transient actor/item data according to lifetime.
- Measure peak RAM and frame costs before replacing permanent buffers or floating-point routines. Prefer fixed-point math where profiling demonstrates a benefit and trace tests preserve behavior.
- Generalize the hardcoded 21-sector Old Town route and 24-sector index limit. Use map-specific indexes, sector adjacency, directional prefetch and consistent boundary collision/visibility.
- Restore original atmospheric systems, including fog, ambient/BGM layers, snowfall and flashlight effects, as the shared infrastructure permits.

**Done when:** The engine can support larger maps and multiple actors without route-specific streaming hacks, resource overlaps or unacceptable stalls.

**Implemented:** VRAM bank sizes, palette regions and the church texture
allocations are shared by the room renderer and bounded actor uploads.
Split Head and Dahlia were exercised in melonDS DSi mode. The streaming
index uses per-map capacity, computes adjoining sectors and prefetches
along movement. A 30-sector host fixture and a two-way Bloch Street
replay passed. The current Old Town coverage follows the same route.
The converter clips collision edges along a shared chunk boundary
where both floors continue at walkable height. This reopens the hall
in Gordon's house where the previous converter blocked the original
crossing. A comparison of the local assets found no collision changes
in the 21 outdoor Old Town sectors.

Enemy uploads use three independent 32 KiB slots in Bank B, each
with 16 palette rows above the church items in Bank E. The piano
cursor uses Bank F. In melonDS 1.1 DSi mode, three synthetic species
drew over an Old Town sector that filled all 128 KiB of Bank D.
Their textures stayed intact through a forward and reverse sector
swap. The piano cursor matched the previous layout pixel for pixel
before and after it moved. Earlier courtyard timing on Bank D
averaged 33.423 ms over 120 submissions, with a maximum of 33.565 ms.
The DSi uses the shared fixed-point angle conversion for combat, the
locker body turn, the roof valve and Split Head's wheel detour. In a
melonDS DSi microbenchmark the conversion ran about three times as
fast as `atan2f` on 16,384 calls. The largest difference across the
sampled directions was one Q12 angle unit. Native replays exercised
the locker, the roof valve, wheel obstruction and courtyard gunfire.
The roof valve mesh now uses its baked world pivot and the room origin
for its rotation. In melonDS DSi mode it stayed in view throughout the
sampled opening shot and the plugged-drain sequence flushed the key.
Audio handles protect reused channels. Scene-owned buffers wait for
ARM7 to stop playback before release or reuse. The release paths ran
in melonDS DSi mode for the phone, shotgun stall and Dahlia dialogue.
Split Head's animation, mesh and PCM now allocate on arena entry and
release on exit. The room inspector's static BSS fell by 425,264 bytes.
A melonDS DSi replay loaded the boss, left the arena, confirmed model
release and loaded it on return. The courtyard shares its Grey Child
model and 58,128-byte sound bank across both enemies. The bank uses the
same bounded PCM reader as Split Head. A melonDS DSi replay confirmed
the courtyard allocation and its owned channels were released on exit,
then loaded the bank again on return. Peak arena RAM, physical DSi
verification, larger maps and atmosphere work remain open.

## 7. Verification throughout implementation

- Keep `master` playable and synchronized with `diagnostics/dsi`. Isolate diagnostic hooks and save naming from production logic.
- Reuse the existing PS1 reference frontend. Add reproducible native regression runs covering continuous school progression, Split Head, post-boss travel, church and bridge, including reverse transitions and cold loads.
- Compare original state, inventory, health, positions, animations, collision, camera, event timings and combat. Record any intentional hardware-specific deviations.
- Measure frame pacing, missed VBlanks, peak RAM, VRAM/geometry usage, SD reads and audio on melonDS and physical DSi/DSpico when available. Investigate the documented console-SD save stall.
- Keep native 256×192 output and original gameplay timing independent of rendering cadence. Preserve working original asset extraction and hardware rendering optimizations.

The production ROM now completes a continuous replay from a fresh Music
Room start to a new infirmary notebook. It solves the piano, declines and
then accepts the silver medallion, backtracks through the Music Room and
infirmary doors, descends the east stairs and opens the landing latch.
The tested door and stair arrival poses match the USA 1.1 reference.
A fresh melonDS process restores the saved pose, full health, latch and
one silver medallion from the generated version 5 notebook. The replay
runner lives on `diagnostics/dsi`.

The released melonDS 1.1 can stall when its DSi SD controller receives
a single-sector write before data reaches the FIFO. A 40-byte BlocksDS
probe reproduced the failure on FAT16 and FAT32 virtual cards. The same
probe wrote its full payload when a diagnostic ARM7 build sent the
one-sector requests through the multi-block command. The upstream
controller fix is included in builds descended from `d7a3c91`. The
official nightly at `068ef39` ran the complete infirmary replay,
including save and cold load through `sd:/sh1dsi`, with the production
ROM and its standard BlocksDS ARM7 core.
[melonDS SD/MMC fix](https://github.com/melonDS-emu/melonDS/pull/2438)

The same nightly continued from the cold load through the east stair
ascent, Equipment Room and Chemistry Lab. The tested arrivals matched
USA 1.1. Using the Chemical by touch opened the hand and the pickup
awarded one gold medallion.

## Execution order

1. Repair regression fixtures and establish the new game-state/save schema.
2. Implement inventory, item management, basic bottom-screen touch UI and core controls alongside the camera module.
3. Migrate existing rooms and events incrementally to the new camera and map/event architecture.
4. Establish shared actor/combat and resource/streaming systems.
5. Resume campaign expansion into Central Silent Hill and Alchemilla Hospital after existing progression passes the regression suite.

Make focused, incremental commits. Avoid duplicating upstream gameplay algorithms with per-room approximations. Use the original implementation wherever practical, adapt hardware-facing code to DSi constraints, and verify behavioral equivalence before deleting working paths.

### Current priorities

1. Link the school and tower replays, then extend the continuous run through the Otherworld, Split Head, church and bridge before campaign expansion.
2. Extend the extracted interaction table and shared dispatch to more player-triggered events.
3. Verify shared mechanics against more representative mixed encounters and measure streaming on physical DSi hardware.

**Review scope:** Both branches were inspected. The checkpoint fixture failure was independently reproduced. Other hardware and PS1 comparisons are based on repository evidence and documented traces; validate them during implementation.

## Room catalog and sector ownership

- Reference is USA 1.1 (CUE track SHA-1 `34278d31d9b9b12b3b5db5e45bcbe548991ecbc7`) and [the pinned map indices](https://github.com/shdecompilations/silent-hill-decomp/blob/ecbb0d8e3881cf2f0cb9fa700f3bb1a74b6d34ce/include/bodyprog/map/map.h). Overlay zero is valid. The two unused test IDs remain addressable.
- BlocksDS sample returned true from `isDSiMode()` in melonDS 1.1. Production `make -j4 sdcard` verified 89 assets. A private DLDI boot reached room 39 at (-409605, 81765), yaw 1024, health 409600. ARM9 BSS fell from 2,011,528 to 2,002,168 bytes. This excludes heap and stack.
- Host sector checks compared all 21 prefetched payloads byte for byte, starting from the bridge end. Maximum payload was 496,392 bytes, with at most 8,192 bytes per call. Checked four single-sector interiors, restored boiler selection, rejection outside coverage, a synthetic 30-sector index, seam walls and run-speed boundaries. Regeneration matched 247 transitions and ten interactions. No campaign replay or hardware timing was performed.

## Sector crossing and enemy lifecycle

- In the melonDS DSi room inspector, start at the west school exit, run east to x = −260 m, then turn south. Active sector changed from 0 to 1 at an observed Q12 pose of (−1063618, −764437). Straight east alone stayed in sector 0. No data past Orridge Bridge was used.
- The same inspector entered courtyard room 23 with two enemy slots. Movement changed z from −280576 to −277668 at full health. The native build verified 89 assets. No timing or species parity claim follows from this check.
- The host encounter fixture passed ASan and UBSan with three synthetic species, missing grab handlers, failed loads, duplicate slot checks, cylinder overlap and vertical clearance, 40 m unloading, persistent defeat masks and radio filtering. The query follows [USA 1.1 NPC processing](https://github.com/shdecompilations/silent-hill-decomp/blob/ecbb0d8e3881cf2f0cb9fa700f3bb1a74b6d34ce/src/bodyprog/events/npc_main.c) for per-axis Q6 truncation, strict 32 m cutoff, authored ties and interior chunk filtering. The port uses a bounded cylinder pass. Full PS1 contact parity remains open. Negative-health exterior corpse cleanup at 24 m remains untested because the current actor clamps health to zero.

## Earlier route checks before the engine checklist

- The linked production run reached the Otherworld from a fresh piano start after two cold loads, preserving both medallions, the Chemical and two medical supplies.
- A focused run matched the original Otherworld intro's settled player pose and collected the Rubber Ball. Another retained the Picture Card after touch use opened West Hall.
- Manifest version 12 covers ten extracted facing points. The latest regeneration reproduced the other 88 assets byte for byte.

## Manifest 13 and field interactions

- USA 1.1 regeneration matched 88 unchanged assets. Only the interaction table and its manifest entry and version changed. The transition fixture verified all 247 transitions and 22 facing points, including both approaches to the Gordon notebook. Host and native manifest checks passed malformed and truncated package cases.
- The melonDS DSi inspector started room 57 with key 72. Select at the entrance left the panel idle. After walking around the obstruction via z = 1421170, Select at (−172534, 1416665), yaw 1073, started the motor. The prompt completed with flags 0x0c000000 and panel phase zero. No campaign progression was run.

## Manifest 14 and PCM residency

- Rebuilt the USA 1.1 package. The new six field banks preserved PCM, rates, levels and pan for all 45 previous tone IDs, including both sample repeat offsets. The other 88 assets were unchanged. `make -B -j4 sdcard` checked 95 files.
- ARM9 BSS decreased from 2,002,160 to 1,228,208 bytes. Dynamic field PCM is 315,392 common bytes plus at most one of 71,344 (keys), 29,624 (medals), 76,776 (boiler), 17,864 (card) or 112,504 (roof). Separate room allocations cap statue PCM at 80 KiB and bridge one-shots at 64 KiB. The old statue array held 40,960 **16-bit samples**. These figures exclude other audio, stack and general heap usage.
- ASan/UBSan host tests covered switching, same-bank reuse, malformed selection, stale handles, loop points and queued stop fences. Production boot reached the piano in melonDS 1.1 DSi mode. The inspector observed common and keys pointers at startup, common only on bridge entry and a successful motor and lowering sequence. Audible mix and hardware latency remain unverified.

### Channel priority

- A sanitizer host mixer filled 16 channels, rejected same-priority starts, displaced radio before effects, then admitted stereo dialogue by replacing the oldest effects. Stale stop and owner release preserved the replacements. The 95-asset build booted at the piano in melonDS DSi mode. Hardware contention and listening checks remain open.

### Pocket Radio and notebook switches

- Manifest 15 adds 47,264 bytes of PCM from BASE.VAB. Effects 1321 and 1322 run at 12,371 and 10,982 Hz with 56- and 112-sample loop starts. All 95 earlier assets match byte for byte. ARM9 text/data/BSS measured 269,468 / 600 / 1,228,344 bytes.
- Sanitizer tests covered attenuation, three candidates for two voices, stable identity on crossing, dialogue preemption, recovery, shutdown, invalid switches and all 524 interrupted save lengths. SHGS v6 reuses the reserved byte. Versions through 5 are obsolete.
- Production booted at the piano and cold-loaded an isolated infirmary record with both switches off. This room lacked normals and ignored Y. The DSi room inspector showed simultaneous handles for courtyard slots 3 and 2, both stopped in inventory, silent on exit with radio off and restarted with new handles after re-enabling it. No volume calibration on hardware.

### WorldEnv lighting and fog

- Manifest 16 contains 97 assets. The decoded USA 1.1 BODYPROG matches the pinned decompilation SHA-1. A 316-byte table carries the eight overlay mappings, eight selected presets, map flags, precipitation colors and the original 17-point fog ramp. The DSi resamples it into 32 W-buffer entries.
- Expanding the 17 converted normal-school meshes reproduced all 89,832 prior corners with identical positions, UVs, batches and collision data. The highest combined allocation for points, colors and corners among those rooms was 106,460 bytes in the courtyard. ARM9 text/data/BSS measured 271,228 / 600 / 1,229,264 bytes.
- A sanitizer fixture checked all room descriptors and restored variants, all 316 truncated lengths, both beam endpoints, fog ramps, flash restoration, the boiler override and point lighting. Host checks repeated sector bounds, seam, manifest, bank and interaction tests.
- In melonDS DSi mode, the piano room cycled intensity 2867 → 0 → 2867 with ambient 0 → 56 → 0. Its keyboard opened normally. The infirmary cold load restored the extinguished beam and Y returned it to full. The courtyard radio test passed. The inspector displayed Gordon’s house (13), church and street (1), lobby (2), and arena (9) with the expected fog and light modes. PS1 image comparisons, frame pacing and physical hardware costs remain open.

### Actor lighting and courtyard probe

- Lighting uses func_8005A478’s projected spotlight, intensity and ambient split, approximating surface orientation with one sample per actor. The host sweep checked 69,696 nearby combinations of offsets and facing, distance, directional light, darkness, flash and point-light extinction under ASan/UBSan. A signedness fault near the light was fixed before the final sweep.
- In melonDS 1.1 DSi mode, the inspector at courtyard spawn with two active actors recorded draws 11–100, draining the FIFO before the geometry RAM read. Before and after actor shading the median and p95 intervals were 33.430 and 33.434 ms (~29.91 draws/s mean), with peaks of 4,685 vertices and 1,233 polygons. Mean submission cost went from 10.216 to 10.297 ms. The final sample ranged from 33.280 to 33.583 ms. A separate approach peaked at 4,935 vertices and 1,320 polygons over the last 128 draws and showed both actors emerging in the beam. Production piano light toggling passed. No physical hardware or matching PS1 timing claim.

### Overlay snowfall

- Manifest 17 adds eight header weather bytes. Only environment.dat and manifest.dat changed across 97 assets. Sanitizers covered every environment truncation, 12,000 weather ticks, camera cuts, bounds, lifecycle and both geometry ceilings.
- In melonDS 1.1 DSi mode the school exit held a 33.430 ms median across the first 100 draws excluding ten startup draws. Mean submission rose from 1.882 to 2.465 ms. The snow run peaked at 2,630 vertices and 727 polygons. Inventory paused and resumed the simulation. Checked the restored lobby, yard, house, church and bridge control via the room inspector.
- ARM9 BSS grew 4,296 bytes. Camera-relative snow uses the original horizontal distribution and movement with a single-pass initial age estimate. RGB555 alpha triangles, axis-aligned shelter reflection and flat ground replace the PS1 CLUTs, local variation in boundaries and individual surface queries. No matched PS1 pacing or physical DSi result.

### Room particles

- Sharing storage saved 1,192 bytes of ARM9 BSS. The host exercised 4,096 fire phases, 362 smoke frames and exhausted geometry. DSi room-inspector samples peaked at 3,564 vertices and 969 polygons in the arena and 2,589 vertices and 682 polygons at the lab pour. The lab camera places Harry in front of much of the plume. The inspector supplies the Chemical on lab entry for this isolated check.

### Combat effects

- Manifest 18 adds a 32 KiB A3I5 atlas derived locally from BLD.TIM in the unused end of bank B. Host sanitizers covered all 32 slots, repeated flashes under exhaustion, expiry, four tints, texture isolation, nearest wall in both directions and combat RNG order. ARM9 BSS was 1,233,152 bytes.
- In the DSi room inspector the arena capture showed six flash strips and blood at the first damaging contact. Peak 3,556 vertices and 960 polygons. The four arena edges end at floor level. A temporary corridor fixture produced dust at the north wall and none facing along the corridor. Production booted at the piano.
- Sprite coverage and tints approximate additive and subtractive PS1 blending. Blood uses three of five sequences. Miss dust uses a central trace against IPD walls. Individual pellet marks, moving props and decals remain outside this pass.

### Settings storage and mixer

- SHOP v1 and SHGS v6 share two alternating checksummed files per record. Host checks covered every truncated length, byte corruption, invalid fields, all five ending bits in 32 combinations, and all 524 interrupted notebook writes. Audio tests checked mute, independent gain changes, mono and stereo pan restoration on active voices.
- In melonDS DSi mode a cold start recovered the older settings after a 31-byte write. ARM9 reported brightness 6, mono, BGM 13, SE 5 and Violet. A separate version 6 Infirmary load recovered both disabled switches and respected the flashlight button. Actual streamed BGM remains open.

### Options menu

- Manifest 19 adds only the 49,540-byte options portrait. The menu uses H and I for 48 KiB of 8-bit sub-screen pixels and about 105 KiB of transient heap including the portrait and notebook font. The LCD position is fixed and vibration is omitted.
- melonDS DSi mode verified touch and key changes, brightness 4, both volume levels 15, Black blood, locked extras on a new profile and Self View plus ×6 on a five-ending fixture. A second boot read back the exact 32-byte record. Restore Defaults preserved the ending mask and the player stayed at the piano. Gameplay effects of the control and unlock settings still need separate checks.

### Control overrides

- Host ASan/UBSan checks covered 4,096 masks per layout, toggle cancellation, manual and automatic targeting, 4,096 Self View headings, all six ammo bonuses and the Easy minimum. One box allowed 36 shells in a notebook and rejected 37.
- In melonDS, Type 2 used R for Self View and reversed it correctly. Backward turns moved yaw below and above 1,024 under normal and reverse settings. Forward movement selected clips 3 and 31. Type 3 opened and closed the map with Select. A saved handgun held ready between taps and lowered on the next tap. The head camera uses the original offset and blend with distance to enemies. Camera noise and entry smoothing differ from PS1.

### Title, pause and restart

- Manifest 20 adds the USA interlaced title, resampled to 256 × 192. The title is static. Continue uses the latest valid notebook generation across slots, with no unsaved room checkpoint. Host tests checked fallback across slots for all 524 truncated lengths. The inspector retains direct entry.
- In melonDS DSi mode, Start reached the piano at difficulties −1, 0 and 1. Tests covered title Options, manual load and cancel, Continue, Auto Load to the Infirmary, truncated save fallback, pause to inventory, and confirmed return to title without a second Auto Load. In a one-HP inspector fixture, a Split Head hit triggered Game Over, tips and title. Restart restored full health and the initial inventory. The original tip images still refer to PS1 buttons.

### Status screen

- Manifest 21 adds a 27,812-byte pack of 19 route items and the portrait. The host reads item text, tilt, TIMs and TMDs from USA 1.1. It pre-renders 40 × 30 icons into 143 shared colors. The church pickup sheet now follows TIM02. Only churchitems.dat changed among the existing assets. All labels, descriptions, icon and portrait palette ranges passed host checks.
- The active sub-screen holds the pack and one 57,848-byte menu surface. Only the touch shortcuts remain in VRAM during play. Static portrait border colors follow 39/65/85 HP thresholds. PS1 scanline effects and continuous model rotation are omitted.
- melonDS verified both switches, Look and options, a 17-item fixture, reload from 5/30 to 15/20, healing from 25 to 65 to 100 HP, and key rejection across the bridge room followed by successful touch use at the panel.

### Lower-screen maps and notebook v7

- Manifest 22 regenerates only the manifest and paper map. BODYPROG supplies floor links, file indices and Midwich cell anchors. Nine pages share five sheets. One 107,904-byte sheet and one 57,848-byte menu surface are resident while browsing. Image sampling and the cyan marker approximate the original interlaced view.
- ASan/UBSan covered all header truncations, room availability, both worlds, floor limits, Old Town fixed positions, reversed yaw, zero and negative cell edges, and all 528 torn notebook lengths. SHGS v7 stores the map mask. Older development saves are obsolete.
- Production and inspector built. In melonDS 1.1 DSi mode, X opened the 2F sheet over the paused piano view. R selected RF, Down returned, A zoomed, Right panned, tapping the lower arrow selected 1F. Tap and button swaps restored Status. Holding Up across Exit left the pose at (-409605, 81765, 1024) until a fresh press. No matching hardware timings yet.

### Paper map discovery and ink

- Manifest 23 reads markings and atlas indices from BODYPROG, door flags from the same events as the transition and jammed-door converters, and 27 on-foot discovery regions from overlay events. Door responses, visits and script marks use the existing 52 event words. Only the school circle and check are assumed before the piano entry.
- Map art now includes a 3,072-byte subtractive ink table per sheet. Stamping uses one temporary 16 KiB atlas, then releases it. The 192-color palette approximates overlapping marks. ASan/UBSan checked every one of 193 individual layers against its bounding box, clean reloads with flags cleared, 27 triggers and notebook recovery with event bits. Host transition checks covered 247 records including 186 with a traversal mark and 15 with a locked response.
- In melonDS DSi mode a new game recorded the piano sign and crossing its door added the arrows. The inspector checked separate lock and jammed responses in the Otherworld north hall. A cold-loaded synthetic bridge notebook displayed the street cross, school, church, Gordon and corrected bridge markings. These are isolated checks, without an end-to-end replay.

### Optional live map

- The field retains one 127,908-byte sheet with ink, pending stamps and atlas, plus the 57,848-byte menu surface. Normal position changes refresh only affected rows in the existing VBlank. Visits add ink in RAM. Room changes release the sheet and reload the current owned floor. The paused view remains the default.
- Host sanitizer checks added marks one at a time, verified no repeated darkening and compared the final result in PS1 draw order. Production melonDS DSi testing covered touch drag, switching floors, Live from another floor, rotation, a music-room exit, a newly drawn arrow, Status, Map, START and Live Off. ARM9 pointer reads confirmed release and reallocation.
- In the DSi room inspector, 100 draw intervals during continuous turning at the piano averaged 33.4303 ms both ways, median 33.430 ms and p95 33.433 ms with shortcuts or 33.434 ms with Live. This sample does not establish physical hardware performance or a matching PS1 benchmark.

### Inventory screen reference checks

- Manifest 24 changes only the inventory pack. The 47,584-byte file holds 19 pre-rendered item poses, the portrait cropped to the USA 1.1 UV window and two lookup tables. The health scan updates 60 screen rows every other VBlank while Status is open. Its tint and subtractive shading approximate the original blend and flicker.
- Compared empty and populated screens with both supplied references in melonDS 1.1 DSi mode. All six cyan bars measured the same at both ends. The seven rows had blue values of 24, 73, 130, 195, 130, 73 and 24. Command navigation moved the corner frame and selected a green row. Host checks covered all icons, palette ranges, names and descriptions.
- Production checks covered the empty strip, Map and back, two switches, a 17-item notebook, touch selection, Stock changing from 5 to 15 with reserve falling from 30 to 20, healing from 25 to 65 to 100, Look and Options. The bridge inspector rejected key use away from the panel and accepted it at the panel. Both builds passed and the SD package verified 101 assets.

### Event-controlled passages

- Manifest 25 stores four original IPD edges and a two-byte controller per affected room or sector, adding 66 bytes each to the boiler, restroom and street packages. The active prefix of the existing edge pool covers the stall (SU0001 group 1), gate (SU01FE group 2) and span (THR05FD group 3). Opening a passage skips its perimeter for movement, sight and nearest hits.
- ASan/UBSan checked both door faces and the span at and above the wall top, all controller combinations, short headers and invalid indices. The street camera selector covered 39,854 floor samples across 21 sectors. Production and inspector builds passed with 101 assets. The melonDS DSi inspector confirmed four controlled edges in each interior, zero on leaving and a street sector 0 to 1 crossing.

### Status as the pause screen

- START enters Status directly from gameplay and the live map. START or B resumes, with B returning from Look first. SELECT opens Options on Types 1 and 2, and X does so on Type 3. The field item shortcut is unchanged. Return to Title requires confirmation inside Options. The inspector shortcut is now L + R + START.
- In production melonDS 1.1 DSi mode, a button-only test opened Status while aiming. The simulation clock and player animation stayed fixed through equipment changes, Look, Map and Options. Closing with movement, ready and action held gave no free movement or shot. Live to Status, Extra Options, canceling and confirming Return to Title and touch shortcuts passed.
- The inspector's inventory_pause.py test paused Split Head mid-fight. Player and boss frames, both health values, boss position, fire clock and geometry sequence froze while the portrait scan advanced. Equipment changes took effect. B resumed the fight with all six rounds intact. The emulator's lid switch suspended both gameplay and the inventory scan, then restored each on reopening. Physical sleep, wake and audio behavior remain unverified.

### Independent object poses and lighting

- Manifest 26 stores each prop's original baked pivot in an eight-byte record. The existing ten-byte lighting points carry a state ID, with a contiguous range per object. Two rooms needed additional points at seams. The largest increase was 20 points in the locker room. The fixed ARM9 part table uses 1,640 bytes. Peak outdoor sector size is 496,394 bytes.
- Checked all 40 nonstatic object IDs, batches, point ownership and table offsets across 50 flat assets and 25 indexed sectors. Sanitized host comparisons checked inverse light transforms against translated and rotated vertices around all three axes in both interior scales for spot, directional and point sources. Geometry uses the DSi matrix stack.
- In the melonDS 1.1 DSi inspector, the two lobby fans each had 52 lighting points and independent angles. START froze the poses and B resumed them. For a 100-draw lobby sample discarding ten warm-up draws, median interval held at 33.430 ms and p95 at 33.433 ms. Median submission rose from 4.127 to 4.285 ms. Peak geometry stayed at 1,985 vertices and 499 polygons. These are emulator measurements.
- Production and inspector builds passed with 101 local assets. Focused checks covered the boiler gate, restroom, storage, bridge panel, active arena combat pause, and production notebook continuation through Status, Map, Live, Options and title return. Physical hardware and matched PS1 pacing remain open.

### Door and interaction dispatch

- BlocksDS production and inspector builds passed with 101 assets. The host checks matched 247 transitions and 22 interactions. The sanitized door fixture covered notice retry, wrong and correct keys, both latch directions, closure after Gordon and traversal markings.
- In melonDS 1.1 DSi mode the inspector showed distinct locked and jammed notices. The bridge rejected the key away from the panel and set the power flag at the panel. Production crossed into the school corridor and displayed the map. A separate piano fixture solved the puzzle and verified that START skipped the medallion sequence, then opened and closed Status.
- The arena pause test again froze the boss, player, geometry and flame clock during keypad equipment changes. No route replay.

### Map and room catalog

- The C and Python overlay IDs match all 45 pinned e_MapIdx entries. The eight packaged overlays reproduced camera, environment, transition and interaction data byte for byte from the disc. The host catalog test checked 56 rooms and six restored variants, including assets, audio, entry scenes and rejection of absent camera data. The ARM9 descriptor tables shrank from 3,480 to 3,264 bytes.
- Production and inspector builds passed. The host checks covered environment selection, save recovery and sector seams. In melonDS DSi mode the inspector crossed outdoor sector 0 to 1, production crossed the first music-room door, and the keypad-only Status test returned to title from a loaded notebook. Later areas remain unpackaged.

### Backward evasive step

- Manifest 27 adds HB_BASE frames 240–247 to movement.dat, increasing the frame pool by 1,248 bytes. Only movement and the manifest changed in a clean conversion. Both BlocksDS builds, manifest and audio checks, and the combat, collision, encounter and particle host fixtures passed.
- Production melonDS DSi mode measured 5,816 Q12 units (1.42 m) of unobstructed travel at the piano. START paused the jump with position, vertical velocity and animation frozen, then resumed to ground level. Down alone retreated and L + Down turned 180 degrees. In an isolated infirmary notebook, holding ready allowed walks in both directions and a sidestep while suppressing the jump. Vertical motion currently follows the floor under the actor.

### Player health and Status

- Player_ReceiveDamage scales ordinary hits by 3/4 on Easy and 6/4 on Hard. MAP0_S00 doubles hits and MAP1_S05 body pressure uses direct subtraction. Fatal contacts clear ampoule saturation. A sanitized host fixture checked all three difficulties, both exceptions, fractional damage, lethal hits, medicine, regeneration expiry and portrait thresholds.
- Both builds verified. A production melonDS DSi notebook fixture healed from 25 to 65 to 100 HP, returned to the field and retained the expected ammunition. The inspector arena pause and version 7 notebook recovery tests passed.

### Impact reactions and protected actions

- Manifest 28 reads directional stagger rates from each overlay. Only the courtyard encounter, arena and manifest changed. MAP1_S05 uses 52 additional push keys from HB_BASE in the mutually exclusive 72-key grab buffer. Scripted control suppresses damage and grabs. Ordinary stagger locks the reaction while retaining damage, following Player_ReceiveDamage.
- Sanitized probes covered pressure saturation, thresholds, directional angles, release and protected contacts. Both builds passed with 101 assets. The melonDS DSi inspector reported 15/15/10/10 in the courtyard and 25/25/20/20 with 20/20 pushes in the arena. Forced overlap from opposite headings exercised both falls, mid-reaction Status pauses and recovery to idle. This tests dispatch, not the frequency or framing of naturally occurring hits.
- Production jump, arena equipment pause and courtyard movement passed. Exact overlap handling, ledges and physical DSi timing still require validation.

### Inventory order and puzzle use

- The USA 1.1 BODYPROG table and decompilation agree on 75 inventory entries. Host checks verified ranks, names and descriptions, the 19 packaged tiles, stacking limits, unordered notebook restore and malformed slots. Later story items remain outside the playable route.
- All six single-use puzzle items passed the field shortcut and explicit selection tests, including rejection and failed loads. Door keys still commit on acknowledgement. Both BlocksDS builds passed with 101 packaged assets. In melonDS DSi mode the drawbridge rejected the key away from the panel and spent it at the panel. The lab spent the Chemical, showed fumes and returned from the close camera on START.

### Infirmary overlays

- Production melonDS DSi mode reproduced the corrupted notebook introduction and the persistent overlay after cancel. The 96 KiB save page overlapped the brightness mask in bank A. Hiding and invalidating the mask before switching formats restored a clean introduction and field view.
- With and without opening the notebook, the close follow camera obscured the pickup meshes. Using the smaller inspection frustum throughout kept both the drink and kit visible at different angles. Accepting both set both collection flags. Save recovery checks and both BlocksDS builds passed with the existing 101 assets.

### School door notices

- The music corridor west door previously gave no response and the paper map stayed unchanged. Manifest 29 packages 15 locked and 36 jammed edges from the original five school overlays. Route handling takes priority. Only jammeddoors.dat and manifest.dat changed. The Otherworld north-west latch now uses the original 1181 arrows flag. The ordinary south hall checks both sides of its east latch.
- Host checks covered all 51 edges, their sounds and marks, 193 map stamps, 27 discovery triggers, 247 transitions, 22 interactions, six puzzle uses and notebook round-trips. Production melonDS DSi mode showed the locked message and mark west of the piano. The inspector exercised locked and jammed doors in the Otherworld upper north hall. No rooms were added.

### DSi short Power press

- The stock ARM7 routes both a tap and the exit chord through the [libnds exit handler](https://github.com/blocksds/libnds/blob/d67b4dc0630c60ee202537114ecddd0eaf092f31/source/common/libc/exit.c#L46-L115). [Pico-Loader](https://github.com/LNH-team/pico-loader/blob/b9f923e59ddced0528e3bd4e2c4f7e00f69b4d60/arm9/source/main.cpp#L263-L292) can install a launcher return stub. The port now invokes systemReboot from the ARM7 loop on a Power request, keeping ordinary exit for the chord. The ARM7 text increased by 48 bytes. Data and BSS sizes were unchanged.
- Forced both BlocksDS builds. The production ROM restarted to Unlaunch on the melonDS DSi Power hotkey before and after the change. In an isolated TWL sample with a synthetic return stub, the chord entered the stub and explicitly invoking the new callback restarted to Unlaunch. Lid sleep and resume passed in production field and Status. The packaged inspector opened the courtyard, paused and switched to the infirmary. The reported physical DSpico freeze remains to be retested.

### Game Over readability

- The host converter shares FONT16 with the notebook and removes blank TIM margins at native scale. All 15 tip cards retained every ink pixel and palette entry. The widest used 255 columns. Only gameover.dat and the host checksum in manifest.dat changed, with no increase in runtime memory.
- Both builds verified 101 assets. In the isolated melonDS DSi arena, the fatal sequence showed the new lettering and tip, returned to title and restarted with 100 HP.

### Midwich door coverage

- Manifest 30 adds 20 school IPDs and an SHTR v5 index into the 247 USA transitions. Host tests checked all 152 reciprocal endpoints, seven latch flags, 76 room descriptors and the existing 51 locked or jammed checks. The new scenes use the existing 3D pipeline. Textures past the 80 KiB scenery area in bank C use the existing bank D upload.
- Focused melonDS DSi checks used the inspector and positioned Harry at the original door edges. All 20 new rooms loaded through gameplay doors in 44 transitions, including both first-floor classrooms, the locker room, the Otherworld entrance and infirmary. Verified the first-floor north latch from the landing and the return trip, the Otherworld south hall locked west response, and the courtyard unlock and return. These checks do not establish full walkability, enemy population or scripted content.

### Model ordering and Midwich checks

- Manifest 31 encodes the near and far buckets selected by the LM header in func_800571D0. Batches use a ±1/128 eye-space scale for W buffering. This replaces physical displacements of up to 24 Q8 units and leaves the model coordinates used for projection and lighting intact.
- Rebuilt both ROMs and 121 assets. Compared melonDS DSi views of the courtyard and Otherworld table and checked the posters after leaving the north classroom. Verified the restored school still reports a jammed classroom door after the bell scene. Continuous camera motion and grazing-angle flicker need a hardware pass.

### Standing animation

- Manifest 32 adds 98 HB_BASE samples (15,288 bytes) to movement.dat. The 40-frame idle was already correct. Player_UpperBodyUpdate also enters a 73-frame look-around after 300 inactive steps at 60 HP or more. The 25-frame exhausted loop uses the original health and exertion rates.
- Production melonDS DSi reached the look-around at step 300, advanced the animation without movement, and returned to idle on a turn. A focused exertion fixture entered the exhausted loop and recovered as the timer decayed.

### Running stops

- Manifest 33 adds the 30 original HB_BASE frames 150–179. Player_LowerBodyUpdate gates the planted-foot stops on five running footfalls and speed of at least 3.125 m/s. Two rising traces test obstacles after ten metres of running. The port approximates the heading check from the two hit depths and uses the IPD edge height when available.
- In a focused DSi music corridor test the two release timings selected different stops and travelled about 1.5 m before returning to rest. A short run and a transition to walking skipped the planted stops. The east end triggered the forward stumble. Sanitized host tests checked high and low edges, openings and glancing hits. Stop timing still needs a physical DSi comparison.

### Music room inspections

- Manifest 34 exports MAP1_S01 points 15 and 16, the SCORE scene, inscription and poem, and the unsolved and solved piano messages. The inspector streams a single page of up to 160 glyphs and shares the existing piano backgrounds.
- Host checks verified 24 interaction records against the disc. In production melonDS DSi the blackboard displayed the inscription and three centred pages. Both choices, keyboard cancellation and the five-key solution worked. The solution returned Harry to the medallion pose at yaw 3840.

### Flashlight and flare

- Manifest 35 uses three spare tiles of the existing 128 × 256 particle atlas for the USA BG_ETC.TIM glow, reflection and streak. The W buffer replaces PS1 framebuffer readback. The torso attachment, preset flags, eye-to-lamp angle and distance determine the effect. Up to 21 quads share the existing particle budget. Alpha blending, shorter streaks and a smaller distant core approximate dim additive sprites on the DSi.
- The PS1 can modulate textures above their original brightness. The DSi now expands the scenery palette at load time and uses a separate 512-byte shading table. Item and actor palettes keep their original range. In the piano shot the median and 99.9th percentile of 8-bit luma were 35–36 and 108 before, 29 and 169 after, and 28 and 162 in the USA 1.1 reference.
- Compared the active 320 × 224 PS1 field downsampled to 256 × 180 against melonDS DSi. Counts of pixels at luma 224 or higher within 40 pixels of the brightest point fell from 42 to 11 on the 1F stair landing (PS1 13) and 98 to 66 in the close corridor shot (PS1 104). Infirmary and 2F stairs also showed smaller glows. A pose-only probe left the previous camera active. Walking up normally settled within 0.02 m of the PS1 eye position and produced seven bright pixels against six on PS1.
- A 90-draw music corridor sample kept a 33.430 ms median interval, 33.432 ms p95, and peaked at 1,114 vertices and 310 polygons. Mean submission rose from 4.119 to 4.240 ms. Sanitized hosts checked the cone, attenuation, geometry cap and room lighting. Both infirmary pickups rotated and collected. Physical screen contrast and timing remain unverified.

### Notebook records

- Save version 8 adds two kill totals and a four-byte completion record. Lethal player hits count independently of Hard respawn rolls. The current route has shooting kills. Fighting totals have a storage and credit path pending the melee controller. The original limits are 4,000 per category and 99 clears.
- MAP6_S02, MAP7_S03 and Ranking_PrepareSavegame supply ending bits, carry flags and score thresholds. A synthetic Next Fear entry started at the existing Midwich entry, reset both totals and enabled the extra option bits. No completion is awarded at the bridge and there is no playable ending yet.
- In melonDS DSi a second fixture restored five fighting kills, 17 shooting kills and two clears in the infirmary. Saving from the notebook retained all six fields in a 536-byte record. Host checks covered all 11 slots, every truncated length, invalid values, versions 3–7 and recovery. The map fixture now reads the interaction count from the asset header. All 193 stamps and 27 discovery triggers passed again.

### Vertical contact checks

- In the shared cylinder test, an elevated trajectory kept the full horizontal velocity and missed a target three metres forward and three metres above the actor. The PS1 character evaluator resolves both components of pitch. The DSi now uses the same path distance to test the horizontal disc, top, bottom and range.
- Sanitized fixtures passed above and below the actor, straight up and down, out of range, behind obstructions, and at the existing level target with unchanged random state. The room inspector reached the arena and applied a hit with contact effects in melonDS DSi. A moving airborne species remains unverified.

### Equipped assets

- The two SHWG files previously retained 135,180 heap bytes together. The larger now needs 83,744 heap bytes, excluding allocator overhead. The three tone records are static. Changing equipment stops the old PCM owner before freeing memory.
- Sanitized host comparisons matched 51,200 ticks of the previous shotgun controller and all 20 shots of the USA 1.1 handgun trace. Checks covered interruption, missing assets, audio release and notebook restore.
- Both builds verified 123 assets. In melonDS DSi, production loaded a synthetic infirmary save and switched during a shot through START. The two counts went from 12 and 4 to 11 and 4, then 11 and 3. The inspector froze the boss and fire through unequip and re-equip and registered arena damage in a separate test. Card latency on physical DSi remains unmeasured.

### Shared equipment and melee

- Manifest 36 packages the original HB_WEP1/2/3/9 clips, right-hand meshes, FUEL.VAB sounds and USA 1.1 BODYPROG attack records. The 64 × 32 pipe and katana tiles use blank rows of Harry's existing texture. Four CLUT rows add 128 bytes. SHW2 allows five batches and 384 vertices. Current melee files are 15,084–27,868 bytes each. The largest equipped file is 84,124 bytes. Only one is resident.
- The private Beetle PSX camera fixture used map 4, room 39, ready at VBlank 120, action at 180–183, 195–213 and 320–479. The local core reported a firmware hash mismatch for the owner's SCPH-7001 mapped to SCPH-5501. The USA 1.1 game image hash matched. The sanitized host controller matched all 26 first contact-window keys by VBlank across the five profiles. Held cycles took 50, 76, 86, 48 and 64 VBlanks respectively for knife, pipe, hammer, katana and axe. These are timing comparisons, not a frame-by-frame pose comparison.
- The previous shotgun comparison passed 51,200 ticks and the handgun replay matched 20 shots. Host checks covered melee ownership and notebook round trips, interrupted attacks, movement locks, obstruction and grab release, kill categories, all 75 item IDs, 24 inventory tiles, the manifest and audio bank release.
- Both builds verified 128 assets. Production melonDS 1.1 DSi loaded a private infirmary save, chained the pipe tap, froze mid-swing in Status, switched to the hammer and started its held animation. The inspector tested all five profiles against courtyard Grey Children. A knife swing missed from the raised entry and connected on level ground. The final hammer run incremented only the fighting counter and peaked at 5,126 vertices and 1,357 polygons. A separate ranged arena hit and pause test passed. Boss melee, moving-target parity, physical pacing and card latency still need checks. No weapons were granted on the production route.

### Field rendering audit

- USA 1.1 model flags select the draw path in func_80057090. Mode 2 uses fixed modulation and additive FT4s. The ordinary lit path emitted opaque GT4s for HAKO2_HI even with the face flag set. Manifest 37 reuses one byte of the eight-byte prop record. Only boiler.dat, otherworldlocker.dat and the manifest changed. The inspector loaded all 11 opaque body-locker quads.
- The MAP1_S00 indicator uses effect 31 from func_80064FC0. At XZ (82000, −66600), yaw 2048, with flag 72 set, the PS1 drew the switch and a red BG_ETC halo. The port approximates addition with the expanded palette and up to two depth-tested quads from the existing atlas. At red minus green ≥100, the comparable side view had 14 pixels before, 30–31 after and 32 in the 256 × 180 PS1 crop. The inspector first visited (86016, −74000) to approach from the same side. A direct position override retained a different camera.
- For 60 draws at that switch, melonDS 1.1 DSi measured 33.430 ms median, 33.433 ms p95 and peaks of 2,592 vertices and 683 polygons. The last 120 VBlanks of the local Beetle PSX capture had 38 complete two-VBlank and 14 three-VBlank buffer intervals. The owner's firmware produced the same hash warning as the melee fixture. The locker probe measured 33.430 ms median and peaks of 1,953 vertices and 539 polygons with a different camera. Physical pacing remains unverified.
- The original ordering tables in the piano, music corridor and two-enemy courtyard views showed flare sprites and screen shading without a distinct floor shadow under the actors. WorldGfx_CharaDraw and the captures gave no basis for adding a projected shadow in those views. This observation is limited to the sampled actors and lighting.
- Sanitized tests tracked all eight animated blood rows for each tint, glow clipping and geometry limits, flash recovery and all prop axes. In melonDS the lobby fans advanced separately, froze in Status and resumed. The arena produced flash, smoke and animated blood. The production piano inspection faded through black and back to the image. Both builds verified 128 assets and production loaded an infirmary save. The existing water, fire and blend approximations remain.

### Field music and ambience

- Manifest 38 adds the route table and six KDT1/VAB banks for eight overlays. The converter checks file order against USA 1.1 BODYPROG and maps the school masks through MAP_ROOM_IDXS. Repeated conversion reproduced all seven files. Both BlocksDS builds verified 135 assets. Production was 356,352 bytes and the inspector 361,472 bytes.
- In the local Beetle PSX piano fixture the song was 18. The first track advanced 1,232 pulses from field frames 60 to 300, about 308/s. The main and piano layers reached 3,957 and 3,930 of 4,096 at frame 300. The owner's firmware had the previously noted hash warning. The port uses the original sound timer and tempo to convert absolute event positions to 60 Hz. It reached full gain by tick 303 in melonDS 1.1 DSi mode. The first key ran at 6,180 Hz. START took ducking from 0 to 2,048 and back while notes continued.
- The DSi inspector switched among the corridor, Otherworld north hall, school street, church and arena. Song IDs 18, 11, 6, 27 and 26 matched the disc. In 90 stationary corridor draws the median interval was 33.430 ms and p95 was 33.438 ms. Peak counts were 1,109 vertices and 308 polygons. Mean submission was 4.168 ms.
- Sanitized host fixtures advanced 10,600 updates per overlay with all layers enabled. Checks covered repeat bounds, disposal, corrupt sample rejection, shared bank reuse, live pitch, volume, stereo, mono, radio priority and a ten-channel ceiling. The largest resident bank has 459,704 PCM bytes and 2,536 bytes of tables. The fixed pool tracks up to 24 notes, giving new notes priority over quieter releases.
- SPU envelopes, pan and release tails are approximations. There is no SPU reverb. Late entries can resume at the loop point. Updates bound catch-up after blocking loads or sleep. State and channel checks do not establish the acoustic mix, card latency or physical DSi timing.

### Field cinematics

- Manifest 39 separates the courtyard scene from subsequent room visits. Repacking retained the original converted caption, pose and XA bytes for the courtyard, boiler return and church. Both BlocksDS builds verified 136 assets. Production was 354,304 bytes and the inspector 359,424 bytes.
- The shared player reads up to 16 KiB of speech per simulation tick. Its two buffers total 806,400 bytes in the courtyard, 725,760 in the boiler room and 1,403,136 in the church. Glyphs add 10,270, 13,272 and 82,476 bytes respectively. The inspector's static BSS fell from 1,264,300 to 963,412 bytes. These numbers exclude actor poses, the separate movie decoder and heap overhead.
- Sanitized host tests checked 28 pages, 25 stereo cues, fade timing, skip windows, cancellation, a rejected read deadline, waypoint endpoints, loop boundaries and yaw wrap. The DMS sampler matched previous CHRC key selection and Q12 interpolation weights across 4,983 ticks. Sector, transition, interaction, map, lighting, audio, collision, inventory and save fixtures passed.
- In melonDS 1.1 DSi mode the inspector's X shortcut exercised both movie transitions. START skipped the movie first and then the dialogue independently. The courtyard, restored boiler and Balkan Church skips all returned at the expected poses with the overlay, stream and voice buffers cleared. Natural courtyard playback used the distinct final position (−74,458, −254,955) instead of the skip warp (−74,465, −254,935). All 20 church captions appeared through natural completion, which returned Harry to (82,576, 82,064) at heading 3,320 and set both completion bits. Game Over during the same conversation left only the film bit set. Hardware SD timing and audible sync still require a physical DSi pass.

### Ground support and ledges

- The USA 1.1 collision routines at 0x8006C838 and 0x8006CA18 select the highest enabled surface, including on slopes. Collision_WallResponse uses a half-metre threshold. The port checks the resolved destination against the starting support and tries each axis on a blocked diagonal. This bounds the check to three attempts. It does not reproduce the full PS1 perimeter sampling or swept collision for arbitrary teleports.
- An absent grid cell formerly behaved as a level floor. Indoor IPD exports can instead cover only the stairs. A check of 50 school door approaches found ten that rely on implicit ground in those rooms. All 12 indexed and outdoor door approaches sampled valid grid cells. No asset change was needed.
- Two new sanitizer fixtures failed against the previous implementation and passed after the change. They cover overlapping polygons in both orders, a ramp, an unsupported drop, a high step, diagonal sliding and a missing cell beside level ground. The original Orridge data supported both directions on the ramp and the seam between chunks. The span blocked movement until lowered. Tests also covered the stall and boiler gates, 21 sector reads, 247 transitions, 24 interactions and 13 airborne cylinder heights across a sloped wall. Real species behavior is a separate check.
- Both BlocksDS builds verified 136 assets. Production was 354,304 bytes and the inspector 360,448. In melonDS 1.1 DSi mode production solved the piano. The inspector ascended the east stairs and walked onto the upper hall floor. It also left the bridge controls and walked down and back up the ramp. Across 90 draws on the descent, the median interval was 16.715 ms, p95 was 16.767 ms and the peak was 3,697 vertices and 983 polygons. Physical timing remains open.

### Finishing actions and Grey Child recovery

- Manifest 40 adds 46 HB_BASE frames (7,176 bytes), expands the Grey Child collision table to 201 keys and adds impact effect 1316 to the common bank (323,848 PCM bytes). Only movement, courtyard enemies, common effects and the manifest changed. Both BlocksDS builds verified 136 assets. Production was 356,352 bytes and the inspector 361,472.
- USA 1.1 functions 0x8007F95C and 0x80070DF0 select a vulnerable slot in front of Harry and track the target from his right foot. A tap selects kick and four held simulation samples select stomp. The shared sweep uses attack records 8 and 9 and the vulnerable damage override from Combat_HitApply. The port adds an obstruction check to target selection. Frame offsets during interrupted recovery and momentum on angled falls are approximate.
- Sanitized tests covered Easy, Normal and Hard stagger thresholds, permanent health loss, both fall directions, recovery, grab release, height, facing, obstruction, range, switching equipment, counters and save recovery. All three control layouts and five melee profiles passed. The new local recovery fixture uses section GC to test the production state transitions without the renderer.
- In melonDS 1.1 DSi mode production loaded the infirmary, played a tap and follow-up and switched equipment during Status. The courtyard inspector used positioned actors. A hit reduced a 120 HP Grey Child to 52, it fell, and Harry approached and stomped. The fighting total advanced once and the spawn bit cleared. Separate runs verified vulnerable poses in both orientations, a missed kick after moving the target, pausing a stomp at frame 3, and recovery to walking from 99 HP without a kill. A 90-draw sample across the finishing actions had 16.946 ms median and 33.468 ms p95 intervals, peaking at 3,971 vertices and 1,077 polygons. Timing and sound balance need hardware checks.

### Full-screen top display

- The old flat-room viewport removed six rows per edge during play and up to 19 during scripted shots. The PS1 couples the border fade to camera tracking in `Screen_CutsceneCameraStateUpdate`. The DSi keeps the camera motion and focal lengths, opens the vertical field of view and applies the brightness layer to all 192 rows. The lighting fixture checks reuse, palette ownership and redraw after a 16-bit overlay.
- Manifest 41 changes only the two movies and the manifest. Both USA 1.1 streams are 320 × 208. Conversion scales to 296 × 192 and trims 20 pixels per side. All 456 frames decoded to 98,304 opaque bitmap bytes each, with identical stereo PCM to version 40. Frame and packet buffers total 197,009 bytes, up 26,676. Both BlocksDS builds verified 136 assets. Production was 355,328 bytes and the inspector 360,448.
- In melonDS 1.1 DSi mode the music room, stair landing, infirmary and courtyard went from six black rows per edge to zero. Bridge controls and school grounds stayed full screen. The courtyard, church and boiler dialogue shots went from 19 rows to zero. Both films passed playback and skip into dialogue. Production covered title, Status, piano entry and cancellation, and a notebook round trip. Original dark areas in art and movie fades remain.
- A stationary two-enemy courtyard sample over 90 draws had a 33.430 ms median and 33.438 ms p95 draw interval. Peak usage was 4,634 vertices and 1,219 polygons. Verify movie throughput, framing and pacing on hardware.

### Hunting Rifle and shared firearm clips

- Manifest 42 adds the Hunting Rifle and updates the inventory and both existing firearm banks. All three read six animation clips and the attack record from USA 1.1 BODYPROG. The rifle uses HB_WEP51, the fourth right-hand mesh and RIFEL.VAB. Its 84,244-byte file includes 70,448 PCM bytes and 248 mesh vertices. The existing single equipped bank limit remains in force. The controller retains 60 Hz tick approximations and uses the shared cylinder model for target distance.
- In the PS1 fixture, map 3 room 13, eight stock decrements occurred on ticks 186, 229, 271, 314, 357, 400, 554 and 596. The port matched within two ticks and refilled on tick 547. A separate tap returned to the ready pose. The local Beetle PSX core warned about the supplied BIOS revision. The disc hash matched USA 1.1. Host checks covered truncated and malformed profiles, darkness, range, aim duration, all 20 handgun events, 51,200 shotgun regression ticks and five melee profiles.
- SHGS version 9 records three independent counts. All 540 interrupted record lengths, invalid ownership and quantities, obsolete versions 3–8 and Next Fear passed host checks. In melonDS 1.1 DSi mode, production loaded an isolated infirmary fixture, locked walking, paused mid-action, saved to a new slot and reloaded it in a new session. The inventory command updated stock from 5 / 2 to 6 / 1. No item placements changed.
- Both BlocksDS builds verified 137 assets. Production was 356,352 bytes and the inspector 361,472. The inspector registered damage and effects in the arena, peaking at 3,563 vertices and 964 polygons during that sample. Status froze the arena through two equipment changes. Hardware timing, pose alignment and sound balance remain open.

### Hyper Blaster and Next Fear

- Manifest 43 adds a 64,832-byte equipped bank with 60,424 PCM bytes. HB_WEP53 and HYPER.VAB use one spare HERO tile and one extra 32-byte palette row. Status grants the item once after a UFO clear. Red, yellow and green follow the existing clear score thresholds. The PS1 controller accessory has no DSi equivalent.
- Local USA 1.1 PS1 fixtures used a synthetic clear. Map 3 room 13 reached animation key 574 at tick 141. Sound 1299 started on ticks 192, 271, 291, 310, 329, 348, 370 and 392. The DSi controller matched within three ticks there and five ticks in map 4 room 39. Beetle PSX warned about the local BIOS hash. The disc hash matched.
- Sanitized host checks covered locked and duplicate grants, 24 pulses, tier damage, obstruction, manual aim, save ownership, all three save round trips and a 67-vertex limit with budget exhaustion. The beam uses depth-tested strips and a small contact triangle. The animated origin can differ from the combat ray. Compared the music-room projection with the PS1 and reduced line width and opacity.
- Both BlocksDS builds verified 138 assets. Production (360,448 bytes) in melonDS 1.1 DSi mode equipped all three tiers, paused during pulses and wrote fresh red and yellow notebooks. The inspector (365,568 bytes) froze the arena during equipment changes and registered normal hit effects. A separate stationary two-enemy courtyard sample of 90 draws had a 33.430 ms median interval, 33.438 ms p95, 4,634 peak vertices and 1,219 peak polygons. Real DSi timing and audio balance remain open.

## Opening checks before the waypoint and camera changes through df262d3

- The five awakening messages have no voice in the map script. The MAP000 ambience loop starts after the crash. The isolated melonDS audio stream contained nonzero samples during M1 and the awakening. The three street regions and the car trigger lead to the 119-frame M2 movie. All four approaches passed a host waypoint replay. The middle route in melonDS ended at (-17.5, 129.5) and activated the first score layer at event 3. Path timing and footstep pitch are approximate. The school shortcut passed the infirmary notebook replay and cold load.
- Cheryl uses a 380-vertex rig, a 16 KiB skin and ten palettes in the first free actor slot. The 973-tick scene includes the three USA XA lines and returns to the road camera at tick 603. Host and melonDS checks covered the captions and voice cues. The DSi replay returned control at (-29, 125) facing southwest. Camera and waypoint timing need a PS1 comparison.
- Four wrong-way triggers play the original reminder and turn Harry back. The host replay covered re-entry, all three alley approaches and 28 map discovery triggers. In melonDS the east exit returned Harry one metre west and restored control.
- Cheryl runs through the street, reappears in the alley and turns at the gate. Host checks cover all three entrances, both silent camera sequences and the spatial gate sound. The west and diagonal routes reached the gate in melonDS. The camera cuts, horizontal visibility test, turns and animation timing approximate the PS1.
- The second gate leads to the nightmare. Returning opens the dead end. A melonDS checkpoint replay verified the match scene, both subtitles, darkness and the warm light on the walls. Backtracking preserved the light and triggered message 26. The gesture uses 21 map animation frames. Cue timing needs PS1 comparison. Harry raises his right arm while walking. The flame follows the hand using the last free tile in the 32 KiB particle atlas and at most eight vertices. Its alpha blending and open hand approximate the original.
- The corpse scene uses two original XA lines resolved through the USA sound table. The host fixture checked the 390-tick sequence and cancellation. In melonDS both captions appeared in the first-person view. The road camera resumed at (-251.12, 218.56) on road 71 with music mask 127. The approach and camera timing are approximate. THRF908 replaces the wheelchair block after the close-up. A host collision trace verified the return path closes at the fence.


## Engine consolidation through 8091694

Version 9 host tests passed all 11 slots and 540 interrupted lengths. The original shell check rejected a valid 200-shell stack without basement flags. The new check accepts it, rejects 201 shells, overfilled magazines and loaded rounds without the weapon. Event access rejects IDs outside 0–1663. The package build passed with 182 assets.

Inventory, kills, enemy masks, difficulty and puzzle, door and pickup flags now live in the session record. Health, saturation, equipment, magazines and switches update the same record. Pose still comes from the movement controller. Version 10 moves pickup completion to the original event IDs. Host tests covered reset, six Cafe pickups, six puzzle uses and 51 door edges. In visible melonDS 1.1 DSi mode on virtual DLDI the piano shortcut passed silver, both door directions, the east latch, infirmary re-entry, two saves and two cold loads with supplies. Resuming the second checkpoint and returning to title cleared the latch and collected items on a fresh piano start.

Host checks passed damage, medicine, saturation, independent magazine reloads, Hyper Blaster, radio preemption and reset. Focused melonDS cold loads restored the synthetic infirmary notebook at 41 HP with nine handgun and four shotgun rounds, and an existing Cafe notebook at 100 HP with 15 handgun rounds. Both matched the notebook inventory, equipment, radio switch, enemy masks and kill totals.

Manifest 75 built and verified 183 assets. The 64,202-byte player file contains the original model, animation clips, 32 KiB skin and 26 palettes from the old music room package. A byte comparison matched all payloads after the split. The other 181 manifest entries were identical. In melonDS cold Continue passed in the Cafe and infirmary, followed by a title restart to the piano.

New Game, the school shortcut, Continue, doors and scripted swaps share room entry. Resource loading is separate from arrival scenes. Title return and failed entries release the field and room buffers. Host tests covered 82 descriptors, six restored variants and ten camera overlays. The visible melonDS DSi replay repeated the school segment through both supplies and restarted from title. All five notebook sites passed cold loads, including synthetic Gordon, church and bridge saves. The Cafe restored one enemy slot and the bridge restored its lowered span and loaded panel. No arrival dialogue started. The synthetic saves do not establish progression. Mid-load media removal remains untested.

The boiler, valve and church bell now retry preempted loops. A host mixer with 16 occupied channels verified initial starvation, displacement by dialogue, reacquisition with the requested volume and pan, no stale updates and owner cleanup. Field banks, radio, mono and stereo checks passed. Confirm audible timing separately on DSi.

The boot contract now comes from the host packager’s 183 required filenames and format tags. Four untagged door notices retain prefix and length checks. Repeat conversion reproduced the version 75 manifest. Synthetic host tests rejected missing or substituted entries, wrong versions, altered tags, truncation and same-size corruption. Boot deliberately reads only prefixes and sizes. In melonDS a missing record with corrected count and a wrong version both produced the manifest error. The valid package restored the Cafe.

### Consolidation gate

- **Build** — At the bounds change, `make -j4 sdcard` verified 183 assets. ARM9 text, data and BSS measured 375,968, 564 and 1,020,152 bytes.
- **Host** — The real door prompt reader reproduced a New Game failure hidden by the door fixture’s text stub. Prompts now initialize and check the shared FONT16.TIM palette independently of inspection models. Malformed pickups, bad sector indices, bad transitions, truncation and reload passed. The disc comparison confirmed 76 paired doors including seven latches. Host traversal passed 120 runs, 14 opening and 21 school sectors. All 193 stamps and 28 visit triggers passed.
- **Capacity** — 254/256 transitions, 152/160 paired ends, 26/32 interactions, 28/48 visits, 6/8 Cafe pickups and 4/4 tiles. The largest street block uses 522,940/524,288 bytes. Manifest capacity follows the generated list.
- **melonDS** — Normal New Game originally stopped at the first opening frame with invalid door notices. After the fix it passed the opening skip, sighting, both gates, match dialogue, fence, three attackers, defeat and Cafe wake. The skipped conversation awarded a handgun with 15 rounds and returned to road 74. Cold infirmary Continue and title restart passed again.
- **Scope** — Ready for scalability. This checks progression within the existing segments. Unresolved PS1 motion and audio differences above, mixed Old Town stress, connected Act 1 progression and physical DSi/DSpico checks remain open.


## Engine scalability through package 78

- **Package 76** — SHR7 gives flat files and SHST sectors the same relative section ends for textures, collision, resources, props and geometry. The converter generates the C contract. Door transition handling is independent of rendering. The original Q8 IPD coordinates now cover all edges including the music room. The draw path still uses lit batches or packed hardware lists.
- **Host** — Two conversions produced identical manifests. All 114 payloads from 81 files matched the prior texture, prop, event and geometry data. Collision matched after accounting for counts and scale. The C reader passed the 82 descriptors, restored layouts, malformed headers and truncated payloads. Host checks passed walls, passages, ramps, 120 street crossings, 21 school sectors and 14 opening sectors. All 39,854 sampled street floor positions selected a camera road.
- **melonDS** — Cold infirmary and Cafe loads and a fresh piano restart passed. The instrumented opening through the sighting passed before and after. Median/worst intervals between cinematic geometry submissions went from 16.759/75.389 to 16.762/72.815 ms. Three swaps peaked at 47.522 then 44.340 ms. Peak sampled live heap grew by 20 bytes to 2,505,464. Geometry held at 2,546 vertices and 694 polygons. Neither run clipped a simulation step or denied an audio request. Virtual DLDI results include profiling overhead.
- **School shortcut** — Both profiling runs passed the infirmary supplies, two cold loads and title restart. Peak sampled live heap was 922,780 then 922,776 bytes with 5,574 vertices and 1,417 polygons. Corridor median stayed at 33.43 ms. Worst changed from 36.14 to 50.19 ms. Repeat before attributing this to the loader. Ten room preparations peaked at 174.82 then 173.91 ms, excluding the minimum door wait. Piano and notebook intervals include modal pauses.

Pickup completion now uses the 18 USA MAP_EVENTS flags from MAP1_S00–03, MAP1_S06 and MAP2_S01. Version 10 keeps both 540-byte generations. Host tests passed 11 slots, interrupted writes, version 9 rejection and the prior inventory and door checks. Flags 616 and 617 address the two shell boxes independently.

Package 77 uses the same pickup records for the Cafe, school, Gordon and church. The original points include both approaches to the picture card and ball. ARM9 BSS fell from 1,020,180 to 751,388 bytes. Inspection models now consume heap only in their room. The build verified 183 assets. Host checks covered all 24 rewards, declines and visibility. The visible DSi school shortcut reached gold with supplies. Cold synthetic loads passed for the infirmary, Gordon, church and bridge.

Package 78 assigns local prop IDs in SHR8. The Cafe uses 10 of 16 prop slots. Geometry matched all 114 previous payloads after mapping IDs back, including 193,253 lighting points and 261,145 quads. The host reader rejected invalid slot references. The build verified 183 assets with 749,852 bytes of ARM9 BSS.

Normal New Game passed the Cafe notebook, including both drinks, the map, knife, Air Screamer defeat and radio. The running replay still expected version 9. The updated host check passed the actual version 10 record, including story flags and kill. A separate visible cold Continue restored 259,282 Q12 health and ten rounds. The infirmary cold load also passed.

The package 79 session run reached a corridor worst interval of 50.20 ms with the same median. The increased worst case also occurred in the package 76 run. No single cause was established.

## Engine consolidation and scalability through e49b24b

At `cadcfeb`, BlocksDS 2.1.0 with Wonderful GCC 16.2.0 built the SD package and verified 182 local assets. ARM9 ELF sizes in bytes were 372,012 text, 568 data and 1,020,004 BSS. At `2434a4b` they are 373,444, 560 and 741,708 respectively, saving 278,296 bytes of BSS. These sizes exclude runtime heap use.

### Consolidation gate

- Inventory, damage, equipment and story progress share the session record. The controller samples pose. Host checks covered 11 slots, 540 interrupted writes, 200 shells independent of story flags, 51 door edges, six item uses and preemption on all 16 audio channels. Boiler, valve and bell loops reacquire lost channels.
- Room entry and cleanup cover new starts, Continue and transitions. Harry’s 64,202-byte player file matched the original payload. In visible melonDS 1.1 DSi mode all five notebook sites passed cold loads including synthetic saves. The school shortcut passed re-entry, supplies and title restart. New Game passed the ambush and Cafe wake after fixing an unintended dependency between door text and the pickup palette.
- The converter and boot loader share 183 required filenames and tags. Boot checks sizes and prefixes. The host verifies full checksums. DSi mode rejected a missing record and wrong version. Mid-load media removal, audible timing and physical DSi/DSpico testing remain open. See the archive for the individual checks.

### Room scalability

Flat and streamed rooms use the same checked sections. All 114 payloads matched after normalizing collision and remapping prop IDs. Host checks covered 82 descriptors, malformed headers, 120 street crossings, 39,854 camera selections and all 24 rewards. Version 10 keeps two 540-byte generations and uses the 18 USA pickup flags including separate shell boxes. Inspection models now load with their room. The Cafe uses 10/16 local props. See the archive for packages 76–78.

Package 79 indexes transitions, paired doors, interactions and visits by overlay. Original layouts keep their doors after the boss. Host comparisons preserved all 254 transitions, 152 door ends, seven latches, 26 interactions and 28 visits in local order. Peak counts are 59/80, 46/64, 6/16 and 18/32 respectively. The SD build verified 183 assets twice with identical manifests. At the overlay migration ARM9 text, data and BSS were 372,020, 560 and 741,724 bytes. Visible DSi mode passed the school shortcut with supplies, title restart and all five cold notebook sites including synthetic saves.

The converter and runtime share capacities. Peaks include 6/8 pickups and 4/4 private tiles, 68/128 batches, 23,240/24,000 street corners and 10,592/11,000 flat room corners. The largest sector uses 522,964/524,288 bytes. Some scenes fill 80 KiB in C, 128 KiB in D or all 64 scenery palette rows. Keep the current visual quality and check limits before adding data.

### Event ownership

The dispatcher keeps the selected field callback until completion, departure or cancellation. Pickups and the statue still advance with player motion. Six puzzle-item fixtures passed, including failed starts and a second use during a modal event. Cinematic fixtures passed preparation, held captions, skip and cancellation. A visible instrumented New Game through Cafe wake recorded 7,814 field steps and no disagreement with the old callback checks. This run exercised dialogue.

Camera selection now returns one DSi pose, up vector, projection and near plane. A host fixture checked independent phone and stall lens changes, automatic roll, vertical shots, weather, map and medallion views. In 463 USA matrix trace samples on roads 67–70, the maximum Q12 component errors were 3 for orientation, 2 for the warp and 29 for continuous tracking. Visible DSi mode passed the sighting and an infirmary cold load with title restart.

Idle preparation now uses the movement result. Two visible New Game runs through Cafe wake reduced alley cinematic submissions from 808 to 723 and idle-step draws from 248 to 163. Intervals rose from 17.43/37.78 to 17.54/49.47 ms median/worst. Both finished without clipped ticks. No throughput gain established.

Field session entry, teardown and ambient maintenance now share one module. Player movement, combat and animation order are unchanged. The SD build verified 183 assets. The school shortcut passed both supplies, cold restores and title restart. Ten room preparations took 64.17/176.60 ms median/worst.

Across scalability, ARM9 BSS fell from 1,020,152 to 741,700 bytes. Sampled live heap rose from 922,780 to 938,544 in school and 2,505,444 to 2,505,464 on the street. School free holes rose from 43,840 to 64,696 bytes. Geometry held at 5,574 vertices and 1,417 polygons. Corridor intervals rose from 33.43/36.14 to 33.43/50.20 ms. Street cinematic intervals changed from 16.76/75.39 to 16.76/71.99 ms. These are instrumented melonDS DSi runs. Keep the variable worst intervals under review.

In visible melonDS DSi mode the isolated Split Head intro passed full playback and START skip after the guard. Input stayed locked during the shot. Both regained road 70 and movement, then fired one shotgun shell. The bridge lowered and returned to road 94. Forced return to title mid-call and mid-lowering released channel handles, samples and panel state. Both restarted at the piano with 938,544 live heap bytes. No callback conflict in these runs. These starts only test existing scenes.

The three completed engine plans moved to [Old Docs](Old%20Docs/sh1dsi-engine-validation-plan.md) in `37f04ea`.

## Engine validation before the Act 1 replays

The production SD build verified all 183 assets. The source-only host group and package suite passed. After Continue, Options and Return to Title, the player clock at idle tick 60 retained a different remainder (23,936 versus 14,080 at cold start). Resetting the half-step and Q12 remainder on new and loaded sessions restored 14,080 in both cases in visible DSi mode. Room transitions and the Cafe wake retain their existing timing.

After skipping the opening, alternating player and snow updates doubled street submissions. Drawing weather with the field brought stationary intervals from 16.71/16.91 to 33.43/33.62 ms median/worst against 33.37/33.37 on the USA PS1 trace. The piano measured 16.72/16.88 against 16.68/16.68. Host checks exercised 12,000 snow ticks, rain and simultaneous combat effects. The sighting replay passed on the revised build.

The shirt no longer clips the flashlight halo in the sampled Otherworld courtyard front view. USA 1.1 draws the flare in front after checking center visibility. The DSi biases front-facing sprites toward the eye while retaining depth tests. At dialogue tick 740 the mean brightness 4–6 and 6–9 pixels from the center went from 134/92 to 161/128 against 164/134 on PS1. Median/worst submissions stayed at 33.43/38.63 ms. The side halo is still slightly bright. See the [validation notes](Old%20Docs/sh1dsi-engine-validation-plan.md) for occlusion limits.

Normal New Game through the Cafe notebook and cold Continue preserved gear and the Air Screamer defeat. Separate school checkpoints preserved health, inventory, flags and defeats through the tower. Full playback and skip returned to road 54. Neither measured leg clipped ticks or lost mixer channels. Seven virtual SD swaps took 31.31/53.87 ms median/worst. Peak sampled live heap was 6,133,608 bytes during the phone test. School geometry left as few as 267 vertices and 547 polygons free. See the [segment budgets](Old%20Docs/sh1dsi-engine-validation-plan.md#segmented-checks-and-budgets).

## Engine checks before Old Town note integration (through manifest 82)

- Room descriptors select flat, indexed or streaming assets. The sector reader owns its file and buffers. The ten packaged overlays share duplicate camera road tables. The catalog, converter and enemy masks share all 45 USA 1.1 overlay IDs.
- The converter pairs 76 ordinary school doors from IPD cells and event points. Seven one-sided latches share their map and travel flags. Scripted exits and the directed restroom route retain their own rules. Additional school interiors have geometry, collision and camera roads. Room-specific pickups, enemies and events remain incomplete.
- The earlier 175-asset production build saved and restored a new infirmary notebook in melonDS 1.1 DSi mode. Host checks covered 21 school exit and 11 opening street sectors and four indexed interiors. The room inspector crossed from sector 0 to 1 in DSi mode.
- The music room uses disc interaction points for the blackboard poem and the piano question. Declining or leaving the keyboard returns directly to the room.
- Enemy slots support optional grab callbacks, distance unloading, animated body separation and the nearest three radio candidates. Courtyard movement passed a short DSi check. Mixed real species remain open.
- Grounded movement checks support after wall and actor pushes. The east stairs and Orridge ramp passed in melonDS. Ledge sliding approximates the PS1 response.
- Inventory follows the original menu order and stack limits. Field events handle contextual item use, arrival features and 26 original interaction points. The room inspector verified key use and lowering the drawbridge. IPD passage boundaries now block movement and sight together. Geometry and lighting share object pivots from the room stream.
- A 323,848-byte common PCM bank stays loaded. Descriptors select one additional field bank of at most 231,616 PCM bytes in the current package. Bridge and lab effects are room-owned.
- Eight scores cover ten packaged overlays. MAP0_S00 uses 2,982 notes and nine samples. Its highest instrument uses half-rate PCM. The all-layers host fixture reached the ten-channel music cap. One buffered sequence and PCM bank uses at most 462,240 heap bytes. Room changes adjust layers, and Status lowers the music while the game is paused. Hardware audio balance and timing need review.
- Dialogue and movie audio can reclaim channels from effects. The mixer protects equal priorities and rejects commands to stale handles.
- The courtyard, boiler return and church share scene playback, with timed camera and actor tracks, subtitle pages, streamed dialogue and separate skip and cancellation paths. The phone scene uses the shared waypoint sampler.
- The Midwich start includes the Pocket Radio. Both interference loops track nearby enemies and can be switched off from inventory.
- All ten packaged overlays use original environment presets. The flashlight uses a separate scenery palette and a depth-tested lens flare. Emissive props keep their brightness as the beam moves. Native alpha blending, point attenuation and W-buffer fog approximate the original.
- Actor tint uses a single sample per actor. A stationary two-enemy courtyard probe measured 33.43 ms median draw interval in melonDS. Physical hardware and wider pacing checks remain open.

## Old Town marker and capacity tests before the Levin house

Visible melonDS 1.1 DSi mode with virtual DLDI, school segment on `2ecf2bb` and isolated fixtures on `570f4a5`. Times below give median and maximum in ms. All 183 assets and the host package tests also passed with `570f4a5`.

- An isolated street test crossed sectors 16–18 with original test markers, 300 snow particles, fog, ten music channels and both radio voices. Three 32 KiB uploads and 48 palette rows exercised bank B alongside its 32 KiB effect reservation. Sector 17 filled the 80 KiB scenery area in C and all 128 KiB of D, using 49 of 64 scenery rows in E. See [bank allocations](Old%20Docs/sh1dsi-engine-validation-plan.md#segmented-checks-and-budgets) for E and F.
- The street peaked at 1,583,080 live bytes, 2,070,592 arena bytes, 546,136 interior free bytes, five free chunks, 2,591 vertices and 711 polygons. Field submissions measured 33.43/44.97. Update and streaming took 0.48/39.13 and draw took 3.22/14.16, including waits. The 108 staged reads took 2.02/4.02 and two swaps 37.03/38.62. Neither leg lost simulation ticks or denied or stole audio channels.
- In `ad7c894`, 116 adjacent pairs screened by floor height, 37 junctions and five isolated layouts passed the header and collision loaders. This screens capacity only. Peaks across sectors were 659,770/671,744 bytes, 478/512 edges, 128/128 cylinders, 29,884/30,000 source corners and 91/128 batches. Repacking preserved UV rectangles, pixels and palettes. The 183 packaged assets regenerated identically.
- The candidates used up to 80 KiB in C, 128 KiB in D and 87/96 scenery rows in E. With all actor and effect allocations the layout reserves 185/2,048 rows. Five melonDS marker runs crossed the largest sector, both repacked junctions and the edge and cylinder peaks. ARM9 BSS was 750,532 bytes. Peak live heap was 1,925,896 bytes, arena 2,390,032 and interior free space 587,624. Geometry reached 2,758 vertices and 746 polygons.
- With the same snow, fog, music and radio load, submissions took 33.43 ms median and 50.06 worst across those runs. Update including streaming peaked at 55.82 ms and draw at 18.76. The 805 reads peaked at 4.54 and ten swaps at 55.72. No ticks were lost or voices denied or stolen. The 478-edge run crossed eastward after a blocked approach from the south.

## Earlier ordering checks before the oblique surface sweeps

- The converter dropped the three farthest func_800571D0 offsets. The Cafe wall (66) and poster (2) were only 2/256 m apart. The W buffer now separates all six ranks by 1/128 of eye depth per rank. Host checks covered 744 Cafe and school models, 60 seam runs, 14 opening sectors and 21 school street sectors. Seven melonDS notebook views showed no further wall streaks across the lettering. The piano shortcut reached the south hall twice and the infirmary with the silver medallion. Check oblique and overlapping fixtures on DSpico.

## Focused Cafe checks preceding the New Game notebook chain

- A focused melonDS replay skipped Cybil, collected two drinks and the flashlight, declined then accepted the map, and picked up the knife. The handgun retained 15 rounds and the equipped slot stayed empty. Four inspection tiles use 8 KiB of bank C. The host fixture checked six independent flags, restored visibility and the radio lock. The map preview uses the paper map palette.

- The Cafe notebook uses USA point 10. A focused melonDS save followed by a cold production Continue restored the pose, 100 HP, handgun with 15 rounds, one drink, flashlight and map. The map opened on the lower screen. Host checks covered 11 slots, 540 interrupted write lengths, the fight lock and the post-fight save flags.
- Cafe inspections use ten ordered PS1 events for eight messages. The host checked the radio and notebook gates in three story states. In melonDS the pinball and blocked door prompts displayed correctly. The collision converter now lets Harry cross the level mat at the exit. All other room files stayed byte-identical.
- The map pickup uses the CAFE2 camera while movement stays live. The 17-bone Air Screamer occupies 8 KiB and six palettes in bank B alongside Cybil in a separate slot. The host checked the 7.5-second wait, turn and distance cutoff. A focused melonDS run showed wings through the blinds and returned to road 73. Both counter pickups still worked.

## Act 1 Cafe exit and alley to the doghouse through manifest 84

- In `54437a2`, SHTR 7 reads both sides of MAP0_S01 event 6 and MAP2_S00 event 40. Host checks verified the event 37 gate, the 152 school door ends, both map zoom rectangles and final ink. The 184-asset package includes 115 Old Town sectors. Peak payload was 626,456 of 671,744 bytes. A camera road covered each of 293,177 sampled floor positions. This leaves traversal and switching in motion open.
- From the earned Cafe notebook in visible melonDS, normal playback, Start at the prompt, Start on the map and confirmation after marking each reached road 26, returned to 74 and exited again without replay. Event 146 and marks 870/872 preceded 874. Health, gear, rounds, kills and 45 defeat masks persisted. A seeded USA run checked the door, camera pose, flag order, map phases and both skips. Compare prompt rollout, fades and return motion separately.
- In `f844218` the package has 186 assets and four more paired door ends. Visible melonDS replayed the earned Cafe save through both gates and checked event 161 during preview, decline and retry. With no outdoor enemies, the street took 33.43/51.48 ms per submission and nine swaps took 40.62/54.26 ms (median/max). Peaks were 1,636,688 live heap bytes, 912,728 bytes in holes, 3,241 vertices and 893 polygons. No lost ticks or stolen voices.
- In `f8b0fa8`, manifest 83 has 190 assets. Visible melonDS checked both sketchbook points, the school note, both Start skips, the Midwich circle, repeat interaction and Look from Status. Two cues started on time with no lost ticks, stolen voices or geometry overflow. Peak live heap reached 2,052,448 bytes. The picture and map took 16.69/29.28 ms per submission (median/max).
- USA reference runs placed the voiced pages 1 and 183 VBlanks after the prompt, ending at 432. Host tests varied the prompt delay. The port preloads the paper map during entry and omits the disc seek. Compare picture brightness, transition timing, sound mix and animation on hardware.
- In `67b4eee` the shared facing ray uses all eight heading bits. Host checks matched 33 USA contacts and all 115 street sectors. The 195-asset package passed the direct Cafe route in melonDS without the alley. Harry inspected the doghouse, took the note, declined the key, retried and inspected the empty doghouse. Both choices matched USA inventory and flags 148/149.
- This run without outdoor enemies peaked at 1,748,592 live heap bytes, 924,136 bytes in holes, 3,081 vertices and 854 polygons. No lost ticks, rejected sounds or geometry overflow. Street submissions took 33.43/65.10 ms and 20 swaps took 40.79/55.98 ms (median/max). Check the long frames under mixed encounter load.

## Opening route and earlier engine limits before manifest 93

- The 345-frame M1 crash leads into OPEN.DMS. The shared scene player follows 73 camera keys, the actor track and five silent subtitle cues. In melonDS, START and uninterrupted playback both ended at Q12 (-24864, 626512) on camera road 26. Movement, 300 snowflakes and empty inventory were checked. The first sector includes scenery across the eastern edge for the camera pan.
- Reproduced corrupt frames during sector changes in melonDS. The renderer now holds the previous frame while replacing textures. A 60 Hz screen capture of the south-to-west run showed no corrupt frames. Each of the two new sectors finished reading before activation, with over 20 m to the previous boundary. Check residual side-street pop-in and swap pauses on DSpico.
- The five awakening messages are silent over MAP000 ambience. The three street regions and the car trigger lead to the 119-frame M2 movie. All four approaches and the four wrong-way reminders passed the host waypoint replay. The middle route in melonDS stopped at Q12 (−72254, 530438), heading 3072. Compare footstep pitch and the other approaches on hardware.
- The sighting holds its three USA XA lines around Cheryl’s run, Harry’s pursuit and Cheryl’s walk. The host finished in 1,083 ticks compared with 1,087 NTSC VBlanks. At release, melonDS placed Cheryl at Q12 (−147056, 489716) and Harry at (−118986, 511694), heading 2560. USA 1.1 VBlank 6535 gave (−147017, 489741) and (−119349, 511451). Check animation blending, audio sync and the remaining 0.11 m player difference.
- Running past Cheryl previously stopped with “Invalid sector data.” in melonDS on two approaches. The alley sector needs 283 collision edges. Both approaches loaded it with the 288-edge buffer (+384 bytes). The host replay now decodes collision in 14 opening and 21 school street sectors.
- After the sighting, B + Up in melonDS hit a false wall at Z 120.30 while the loader read the wrong pair. The shared loader now prioritizes overlapping ground and preloads four adjoining IPDs at intersections. The same run crossed Z 120 and X −40 continuously and reached the alley turn. Restoring scripted movement reproduced the same stop for Cheryl herself. The shared streamer now honors the temporary WorldGfx_CloseRangeChunksInit origin (−40, 127). Both actors crossed. Host checks passed 120 runs across 15 headings, one to four ticks per read and two initial sector choices. Three junction sectors keep geometry within 26 m per axis, including 16 m beyond the switch area. Check distant pop-in and read stalls on DSpico.
- Junctions add 52,896 bytes of static floor storage. The largest sector now uses 522,964 of 524,288 bytes. Two junctions use all 80 KiB and 128 KiB scenery allocations. Another uses all 64 scenery palettes. The reader can request up to 32 KiB per update on urgent approaches. These are allocation limits. Mixed encounters and measured peak budgets remain open.
- The shared waypoint controller matched 1,822,103 decisions over 10,000 routes against the pinned Player_PathWaypointExecute with common math and velocity inputs. It keeps the final heading from the last waypoint. The approach, redirect and fence events now wait for motion to finish. The df262d3 checkpoint chain in melonDS 1.1 DSi mode passed New Game, the west approach, both gates, the match, the fence, the ambush and the Cafe handoff with Cybil’s loaded handgun. The DSi still uses its own simulation cadence and collision implementation.

The converter and loader share limits. Peaks include 6/8 pickups, 4/4 private tiles, 68/128 batches, 23,240/30,000 packaged street corners and 10,592/11,000 flat room corners. Package 80 retains 254 transitions, 152 paired door ends, seven latches, 26 interactions and 28 visit triggers. Earlier engine measurements are in the [verification archive](VERIFICATION_ARCHIVE.md).

## Old Town before mixed encounters

- `98ecaae` selected the expected packed spawn records in 20,088 stationary host cases across all difficulties. `93cb1f6` and `ff83d7b` passed 51,731 Groaner animation steps against the pinned code, 6,900 skinned poses and rejection of a bad collision index. The DSi package and host suite passed. These checks preceded field integration.
- `b948191` matched 180,000 host controller cases against the pinned routines with common math and controlled obstacles. These covered all nine states, 144,361 detections, 763 leaps, 894 bite windows and 13,803 knockdowns. `037d63f` carries weapon shock and Q12 damage into enemy hits. Manifest 94 verified 213 files and passed the host suite. Visible melonDS DSi New Game through the Cafe kill passed. Peak live heap was 2,719,864 bytes, 1,202 polygons and 4,619 vertices, zero overflow and zero denied or stolen voices. Cafe field frames were 33.428 ms median, 50.953 ms maximum. This run precedes street enemies.

## Levin keys and Door of Eclipse before live street encounters (manifests 88–89)

- In `f8ef4e0`, manifest 88 has 205 assets. Host checks covered 166 door ends, including all four fence contacts and their shared arrivals, and each key’s 4,096 texels and 444 UVs. USA 1.1 and the port both mark Lion and Scarecrow during preview if the wall map was copied, even on decline. Woodman waits for acceptance.
- From the earned Levin notebook, a segmented melonDS 1.1 DSi replay entered the dog yard, took Woodman, returned through the angled fence, took Lion at the car and crossed the broken road to Scarecrow. All three declines and retries passed. After walking back to Levin and saving, cold Continue restored the keys, marks, health and enemy masks across re-entry. This run lacked outdoor enemies.
- Peak live heap was 1,883,600 bytes with up to 630,368 bytes in holes, 5,303 vertices and 1,388 polygons. Street submissions took 33.43/55.25 ms, 47 swaps took 40.50/60.88 ms (median/max). No lost ticks, denied voices or geometry overflow. Retest under mixed encounter load and on DSpico.
- In `e1ef8ff`, manifest 89 verifies 208 assets. USA 1.1 lock traces with zero, one and three keys established Lion, Woodman, Scarecrow order, 33 VBlanks per picture change and a skippable 61-VBlank wait. The DS uses 16 blend steps. Host checks covered 27 states, interruption and failed reads. The click uses the indoor VAB confirmed in PS1 memory.
- Cold melonDS DSi replays from earned Levin saves checked no keys, Action with all keys and using Scarecrow from Status. Flags, inventory, final message and resumed movement passed. The Action run peaked at 1,256,920 live heap bytes, 205,504 bytes in holes, 3,501 vertices and 924 polygons. Image submission intervals were 16.72/40.83 ms (median/max). Physical playback remains open.

## Earlier Act 1 measurements before indoor Grey Child integration

Visible melonDS 1.1 DSi mode with virtual DLDI, school segment on `2ecf2bb` and isolated fixtures on `570f4a5`. Times below give median and maximum in ms. All 183 assets and the host package tests also passed with `570f4a5`.

- From the infirmary notebook through the full Otherworld intro, 22,619 steps included 60 catch-ups. The courtyard measured 33.42/50.92 and the intro 33.43/38.67. The 25 preparations took 64.26/164.69. Peaks were 1,616,688 live heap bytes, 77,888 free bytes inside the heap, 5,877/6,144 vertices and 1,501/2,048 polygons.
- In separate fixtures, the courtyard replay again placed both medals. Full and skipped Split Head intros handed off to road 70 and allowed a shotgun round. The full intro measured 33.43/34.15 and combat 33.42/34.34. The arena peaked at 2,298,720 live bytes and 3,677 vertices / 995 polygons. Startup took 512.76 ms. Interrupting the phone and moving bridge released their audio and allowed restart. The phone peaked at 6,133,608 live bytes out of 15,540,184. The complete lowering returned to road 94 and measured 16.80/17.10.
- The winning fight with a skipped arena intro measured 16.97/34.35 ms in combat, 33.43/33.78 during victory and 33.43/46.09 during boiler dialogue. Peaks were 2,298,720 live bytes, 3,690 vertices and 998 polygons. Both voices started on time. No ticks were lost or voices stolen. These are separate melonDS samples with seeded gear.
- USA 1.1 on local Beetle PSX at 59.94 Hz, digital pad and SCPH-7001 BIOS (core expects 5501). The seeded arena intro took 839 VBlanks. Buffer changes took three VBlanks 277 times and two once. In `061c0ad` the full script sets 129 at 836 and 130 at 839. Early skip omits 129. Both melonDS runs won and returned to road 62. Full intro submissions took 33.43/34.70 ms. Light sampled at handoff ranged from 5,822 to 5,992 Q12 after full playback and stayed at 5,670 after skip.
- A host comparison using PS1 time steps and recorded random draws matched 244 ramp steps, 146 active and 144 skipped samples. The USA instruction at 0x800D54A0 uses the second phase before increment. One reset needed alignment within the recorded draws. DSi sine interpolation, nominal time steps, procedural particles and missing random draws from other effects leave visual synchronization open.
- In the seeded PS1 room with film, hands off after the film, event 143 fired at 315 and 134 at 1,454 VBlanks with 218 two-, 336 three- and one four-VBlank interval. Bypassing the film yielded 294 and 1,432. The DSi uses 346 and 1,485 ticks. Compare the actual arena transition, ambience startup, caption advances and actor timing before retiming.
- Across the arena-to-bridge checkpoints, 30,413 simulation steps included 105 catch-ups and no lost ticks. There were 1,274 staged reads and 27 swaps at 36.19/48.66 ms per swap. Peak live heap was 2,633,160 bytes with up to 600,312 bytes in interior holes. The panel measured 16.69/17.11 ms. No voice denials, steals or late cues were recorded.
- The Cafe round trip with normal playback measured 16.71/25.76 ms on the bitmap map and 33.39/34.56 ms outside afterward. Door work measured 186.46/292.28 ms excluding the overlay wait. Peak live heap was 1,320,032 bytes with 60,304 interior free bytes, 2,723 vertices and 712 polygons. Six catch-ups, zero lost ticks, overflows, voice denials or steals. No live street enemies yet.
