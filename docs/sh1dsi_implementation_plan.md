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
