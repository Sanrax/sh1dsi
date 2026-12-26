# DSi diagnostics

## Room inspector

Build from this worktree with `make sdcard` after running
`python3 tools/prepare_assets.py "/path/to/Silent Hill (USA).cue"`.
The local `dist/sh1dsi-rooms.nds` uses the same `sh1dsi/` data
directory as the production build at the same revision. Copy the ROM
to the card root and launch it in DSi mode.

The lower screen opens the room list at boot. Up and Down select a room,
L and R move by a page, A loads the selection, and B closes the list.
Press L+R+Start during free movement to open it again. The top screen
uses the regular room and movement code. The menu has 80 entries, including both restroom routes. Old Town school
grounds starts just outside the unlatched west door. Gordon alley gate
starts at the entrance to the final lane along the route. K. Gordon yard
starts with the key and a locked back door. K. Gordon house starts inside
with both doors available. Balkan Church starts in the foyer after both
scenes. Balkan Church dialogue replays Dahlia's scene and resets the altar
items. Orridge Bridge controls starts at the control-room door with the
Drawbridge Key. Each entry uses the original door or stair arrival when available.
The passage entry starts by the south ladder.
Use OW 1F east stair landing to reach the stair side of the latched door.
Turn Harry around and walk up the ramp to test the two-way stair link.
A return to the picker remembers the last entry while Harry stays in
that room.

A diagnostic launch starts a fresh session. Jumping between rooms keeps the
current puzzle and item state. The notebook writes to separate
`diag*.sav` files while the production build uses `note*.sav`.

## Piano to infirmary replay

Run the production ROM through a fresh Music Room start, the piano, the
silver medallion prompt, both directions of the music-room door, the east
corridor stairs and the infirmary. The replay uses keyboard input, checks
the USA 1.1 arrival poses and creates a new version 5 notebook through the
game menu. It then closes melonDS and loads that notebook in a new process.
The ELF is used to read pose, inventory and flags from melonDS snapshots.
All gameplay changes come from controller input.

Use a private scratch directory, a working melonDS DSi profile, the
matching production ROM and ELF, and the locally generated asset package.
The runner needs Python 3.10+, X11, XTest, xwininfo, xprop, mtools and
the BlocksDS ARM nm tool. It creates a private config and copies the
configured NAND and firmware. It stores the virtual card, snapshots and
logs in a trial directory under the scratch directory.

```sh
python3 "$diag/diagnostics/school_replay.py" \
    --nds "$prod/sh1dsi.nds" --elf "$prod/build/sh1dsi.elf" \
    --data "$prod/dist/sh1dsi" --emulator "$MELONDS" \
    --config "$MELONDS_DSI_PROFILE" --mtools "$MTOOLS_BIN" \
    --nm "$ARM_NM" --scratch "$SCRATCH"
```

The default uses virtual DLDI. Use `--storage sd` with a melonDS build
that includes the [SD/MMC controller fix](https://github.com/melonDS-emu/melonDS/pull/2438).
The original 1.1 release can stall on a single-sector console SD write.
Use `--with-supplies` to collect the infirmary Health Drink and First Aid
Kit after the first cold load, save in a second slot and cold-load the
pose, latch and item quantities from that slot. This option works with
`--through-gold`.
Use `--through-gold` to leave the restored infirmary, climb the east
stairs, collect the Chemical, use it via the bottom screen and pick up
the gold medallion. Set melonDS to vertically stacked 1x screens, with
the top screen first and the menu bar visible, for the touch steps.
The USA 1.1 `save` reference below provides arrival and inventory
comparisons. It starts at the original piano via a private Continue slot.
The `stairs`, `labroute`, `chemical` and `statue` reference runs cover
the upstairs return and the second medallion.

Use `--quiet` for one PASS line per completed milestone. All observation
uses Linux `/proc/<pid>/mem` and the matching ELF. The runner finds the
emulator's main RAM by matching ARM9 ROM bytes. Host-side emulator logs
remain in the private trial directory.

Use `--milestone courtyard --save-state "$SCRATCH/courtyard.ml8"` to
save after both medallions are placed and Harry is back in South Hall.
Then use `--resume-state "$SCRATCH/courtyard.ml8" --milestone otherworld`
to replay only the boiler and tower passage. The next milestone is the
default when resuming. The runner copies the matched `.sav` virtual
card image and checks it against the `.ml8.json` metadata and exact ROM,
ELF, melonDS binary, asset manifest and storage mode. Keep all three files
together in private scratch space. These files contain original game data.

Checkpoint boundaries are the cold-loaded infirmary, South Hall after
medallion placement, the Otherworld after its full intro, Split Head's
arena and Balkan Church. The built-in route ends at the Otherworld.
Supply a `--route-file` with step lists keyed by `split_head` and/or
`church` to develop those later segments. Use the built-in
`school_routes.json` as the format reference. It covers movement,
turns, doors, button actions, room and state assertions and timed waits.
`"@items"` refers to inventory at the segment start.

Run the linked route from the piano before merging a route milestone.

## USA 1.1 PS1 reference

`ps1_reference.c` is a headless frontend for the software Beetle PSX libretro
core. It uses ordinary core defaults, a digital pad, and the owner's verified
CUE and a caller-supplied BIOS directory. The core can use embedded OpenBIOS
when a region firmware is missing. Use a little-endian host. Build with the installed libretro
header and core library. Run in an empty private directory outside Git.
The program writes CSV to stdout and the school route writes five PPMs.

```sh
cc -O2 -Wall -Wextra -I"$LIBRETRO_INCLUDE" ps1_reference.c "$BEETLE_CORE" -lm -o "$SCRATCH/reference"
cd "$SCRATCH"
mkdir -p saves
./reference street "$CUE" "$BIOS_DIR" "$PWD/saves" > street.csv
./reference school "$CUE" "$BIOS_DIR" "$PWD/saves" > school.csv
```

The street route starts a new game and holds Up for 180 VBlanks after 300
gameplay VBlanks. The school route seeds only the live Continue slot and menu
selection. It sets MAP1_S01, room 39, health 100, the piano prerequisite flag,
a position at the keyboard and an east-facing heading. The game's own map
loader and event code then run. The frontend confirms the prompt and operates
the cursor with the pad. Screen captures use the video callback during the
keyboard, hanging-medallion and fallen-medallion states, plus the room before
and after the interaction. For each room view stderr includes the PS1 camera,
upper and lower animation times and 18 local bone matrices. Keep the PPMs and
pose data private.

Each CSV row follows one call to retro_run. Count VBlanks between changes of
the game's active drawing buffer, and cross-check the game's uncapped interval.
Use the longest continuous gameplay segment (state 11, sys 0) on the street
and event 9 step 8 (state 11, sys 10) at the piano. Trim 30 rows from each end.
The game addresses come from the pinned USA symbols and C structures.

Use `walk` in place of `school` to replay the same Continue checkpoint
without operating the piano. The pad holds Left, Right, Down and Up for
60, 60, 180 and 360 gameplay VBlanks, with neutral intervals between them.
Each stderr line beginning with `walk` records the gameplay VBlank, button
bits, Q12 X/Z, heading (4096 units per turn), Q12 speed, keyframe, animation
status and Q12 camera target X/Y/Z. The final Up interval meets the piano.

The `pickup` route completes the piano, walks to the fallen silver medallion
and opens event 11 twice. It selects No first and verifies that control
returns with flag 70 clear and no inventory entry for item 98. It then
selects Yes and requires the flag and one medallion in the inventory.
The trace records the VBlank and Harry's keyframe at each event step.
The first visit also captures the held kneeling pose before item drawing
and during expansion. The private reference-pickup.ppm captures the full
prompt on the second visit. The runner logs the held pose's bone transforms.

The `door` route continues from the accepted pickup. Harry walks to the
door at MAP_POINTS[41], enters corridor room 32, turns around and returns
to music room 39. The two additional private images and camera samples
are taken 120 gameplay VBlanks after each room load. Success requires the
collected flag and one medallion in both rooms. The CSV includes loading.

The `east` route follows the same pickup and first crossing, walks down the
centre of room 32 and uses point 36 at its eastern end. It requires room
31, turns Harry around and uses point 51 to return to room 32. The trace
checks flag 70 and inventory at both ends. The private images and player
coordinates are sampled after 120 gameplay VBlanks in each destination.

The normal-school corridor uses road 18. Compare arrival from the music
room with `camera_chase --arrival 4 32` on the `stairs` trace.
For a focused arrival use `camerawall` with `SH_CAMERA_TRACE=1`,
`SH_CAMERA_POSE='4 39 -417792 95437 0 0'`, and
`SH_DOOR_ARRIVAL='32 -116326 77004 0 0'`. For a stationary turn
use `SH_CAMERA_POSE='4 32 -78500 81920 3072 95'` with no door
fixture. To replay the East Corridor return, use
`SH_CAMERA_POSE='4 31 -208896 201113 3072 0'` and
`SH_DOOR_ARRIVAL='32 -44236 81920 3072 0'`. Record head samples
with `SH_CAMERA_HEAD=1` and run `camera_rail --school-corridor --head`.

The `stairs` route walks south in room 31, turns east and descends the
original ramp. The game triggers overlay MAP1_S00 at point 80 without an
action button. The runner logs positions on the slope and checks room 12
on the first floor with the collected medallion and flag intact. Harry then turns back up the stairs.
The original point 79 loads MAP1_S01 room 31. Success requires the same
inventory and flag after both crossings. The two reference views record
120 gameplay VBlanks in each destination. With `SH_CAMERA_TRACE=1`
and `SH_CAMERA_HEAD=1`, the first East Corridor visit exercises the
School Corridor rail with `camera_rail --east --head`. Give
`camera_chase --arrival 4 31` the final visit after the stairs.

For both door rails into the ground-floor landing, run `camerawall`
with `SH_CAMERA_TRACE=1 SH_CAMERA_HEAD=1` and set
`SH_CAMERA_POSE='OVERLAY 13 611123 81920 1024 0'`. Use overlay 3
with `SH_DOOR_ARRIVAL='12 438271 201113 1024 0'`, then overlay 9
with `SH_DOOR_ARRIVAL='12 438271 201113 1024 138'` to seed
the restored east latch. Check the stderr logs with
`camera_rail --school-landing --head` and
`camera_rail --restored-landing --head`.

For the boiler doorway rail into the basement, use overlay 3 or 9
with `SH_CAMERA_POSE='OVERLAY 2 91750 -79872 1024 0'` and
`SH_DOOR_ARRIVAL='3 221183 -70451 1024 0'`. Use
`camera_rail --school-basement --head` or
`camera_rail --restored-basement --head`.

To test the camera inside the boiler room, use overlay 3 or 9 with
`SH_CAMERA_POSE='OVERLAY 3 221183 -70451 3072 0'` and
`SH_DOOR_ARRIVAL='2 91750 -79872 3072 0'`. Check each stderr log
with `camera_chase --arrival OVERLAY 2`.

For the post-boss return, run `camerawall` with
`SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1 SH_BOILER_RETURN_CAMERA=1`
and `SH_CAMERA_POSE='9 2 87859 -62504 2048 0'`. Repeat with
`SH_BOILER_RETURN_SKIP=1`. Run `camera_chase --boiler-wake` on both
logs to check the handoff from the final authored shot to road 62.

For a stair descent, run `camerawall` with `SH_CAMERA_TRACE=1`,
`SH_CAMERA_WALK=1`, `SH_CAMERA_END_ROOM=3`, and
`SH_CAMERA_POSE='OVERLAY 12 453850 174489 1024 0'`. The first
complete basement eye is `228075 -10240 -78577` in both overlays.
To compare the descent along the full ramp from that pose, use
`SH_CAMERA_POSE='OVERLAY 3 237568 -77824 3072 0'` without an
end room. Use `camera_chase --arrival OVERLAY 3`. For the opposing
walk, use `SH_CAMERA_POSE='OVERLAY 3 226500 -76950 1024 0'`
with `SH_CAMERA_END_ROOM=12` and `camera_chase --follow OVERLAY 3`.

To take the stairs from the basement, run `camerawall` with
`SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1 SH_BELL_CAMERA=1` and
`SH_CAMERA_POSE='OVERLAY 3 237568 -77824 1024 0'`. Use overlay 3
with `camera_chase --school-basement-return`. Use overlay 9
for the church bell and repeat with `SH_BELL_SKIP=1`.
Compare the two scene returns with `camera_chase --scene-warp 9 12`.

The `infirmary` route reaches the first floor with the silver medallion,
unlatches point 50, crosses room 13 and enters the infirmary through point
37. It verifies map flag 1079, returns through point 40 and checks the
hallway spawn and heading. Harry re-enters, walks to the desk, operates
point 89 and samples the
original save interaction after 100 VBlanks. The replay stops before writing
a memory card.

Use `camerawall` with `SH_CAMERA_TRACE=1 SH_CAMERA_WALK=1` to check
both axes of the infirmary. Set `SH_CAMERA_POSE` to each row of
the following table using overlay 3 or 9. Pass the four stderr
logs per overlay to `camera_chase --arrival OVERLAY 9 camera.dat`.

| Pose | Road switch |
| --- | --- |
| `OVERLAY 9 241000 577400 1024 0` | 39 to 40 |
| `OVERLAY 9 252000 577400 3072 0` | 40 to 39 |
| `OVERLAY 9 252000 576000 0 0` | 40 to 41 |
| `OVERLAY 9 252000 584000 2048 0` | 41 to 40 |

For the direct doorway arrival, use
`SH_CAMERA_POSE='OVERLAY 13 591462 77004 2048 0'` and
`SH_DOOR_ARRIVAL='9 233472 587366 2048 0'` without
`SH_CAMERA_WALK`. In both overlays the first complete room 9
sample uses road 39 and eye `251904 -6144 577536`.

The `save` route continues through the notebook text and the original card
menu. Use an empty scratch save directory. The replay checks the first
slot on the emulated memory card for a valid checksum, infirmary location
4, room 9, the unlocked door and one collected silver medallion. It reports
the stored position and heading. The runner reads the card in emulator memory.

The `drink` and `kit` routes seed a private Continue slot at a standing pose
beside MAP1_S00 point 97 or 98. Controller input opens the pickup, selects
No, opens it again and accepts. The runner verifies flags 608 and 609 and
inventory IDs 32 and 33 as appropriate. The CSV records each draw-buffer
change and stderr records item loading, expansion, prompt steps and return
to gameplay. Keep the generated idle and prompt captures private.

The obstacle routes seed a private Continue slot in the first-floor
hallway or the southern hall. After 120 idle VBlanks, Harry walks
forward for 240 VBlanks. Use the last position in stderr to compare each
stop with the native port. The routes cover the west double door
(`obstacle0`), the western wall fixture (`obstacle1`), the southern
hall lockers (`obstacle2`) and the infirmary door (`obstacle3`).

The `courtyard` route seeds a private Continue slot in southern hallway
room 13 with the first-floor latch open and the silver medallion collected.
It uses point 5 to enter courtyard room 23, walks down the entry ramp, then
turns and returns through point 3. The runner checks the two spawn poses,
the latch and the inventory. Use the continuous room 23 gameplay segment
for frame pacing. The three private captures record entry, walking and
return. Stderr includes camera, fog and lighting values for those poses.

The `clock`, `sun` and `moon` routes seed the player within action range
of points 13, 14 and 15 in courtyard room 23. Neither medallion has been
placed. They use the pad to open and dismiss each inspection. Stderr reports
the VBlank for every event step. The front door route captures its in-world
lock message and the stopped clock close-up. The others capture their empty
receptacles. The runs verify that inventory and the first-floor latch survive.

The `towerstairs` route seeds Harry on level courtyard ground facing the
locked tower door, walks up to the stop, and backs down. Stderr records
Q12 X/Y/Z and heading every six gameplay VBlanks, including the flat
ground and landing. The native collision check can evaluate the same
horizontal coordinates against the converted courtyard surface planes.

The `north` route seeds a private pose by courtyard point 4, crosses into
room 16, walks into the hallway and returns through point 6. It verifies
both spawn poses and that inventory and the first-floor latch survive.
Use the continuous room 16 segment for PS1 frame pacing.

The `north-otherworld` variant starts after the MAP1_S02 intro at
courtyard point 7. It enters room 16 through point 9 and returns to the
courtyard. The same spawn checks apply, and the variant also verifies
the map and intro flag after both loads. The Otherworld interior
uses the original `SU0304.IPD` chunk.

Use `north-otherworld-dark` to switch off the flashlight before the
hall trip and check fog after both loads. Run `north-otherworld-lobby`
in a different scratch directory to continue through the central hall
door, from point 59 to point 62, then return. This route verifies
both additional poses and records the entry cameras.
Use `north-otherworld-side-hall` to replay the nearby doors at points
60 and 72. It verifies both poses in rooms 16 and 17 and captures the
settled views for the next native room.

Capture stderr with `SH_CAMERA_TRACE=1 SH_CAMERA_HEAD=1` for those four
replays and for `otherworld-west-north-latch` and `otherworld-storage-ball`.
Pass the six logs to `camera_rail --otherworld-north --head camera.dat`
to check all five routes into North Hall. Also pass the lobby log to
`camera_rail --otherworld-lobby --head camera.dat` to check the camera
on the other side of that door and the handoff into the lobby chase road.

Set `SH_COURTYARD_RETURN_WALK=1` for the normal-school or Otherworld
North Hall round trip to walk away from the courtyard doorway on
return. Use `camera_rail --otherworld-courtyard --head` for the
`north-otherworld` and `north-otherworld-dark` traces. The
`clock-otherworld-light` trace drives `camera_chase --courtyard-intro-end`
through the full intro handoff and subsequent walk. Run
`clock-skip-otherworld` with `SH_COURTYARD_INTRO_WALK=1` for
`camera_chase --courtyard-intro-skip`. Both chase comparisons use
`SH_CAMERA_TRACE=1`.

The `otherworld-east-hall` route uses side hall point 71, walks against
the east hall barrier, and returns via point 70. It samples both door
cameras, the barrier stop, and continuous room 12 frame pacing.

Use `camera_chase --otherworld-side-hall` with the
`north-otherworld-side-hall` trace. Then run `otherworld-east-hall`
with `SH_SIDE_HALL_WALK=1 SH_CAMERA_TRACE=1` and pass the return
segment starting at the first `vc` record for map 5, room 17, road -1.
That segment begins during the return load. The comparator covers the
initial warp and subsequent walk for each entrance. Use
`camera_chase --otherworld-storage` with the `otherworld-storage-ball`
trace to check the storage room entrance and the walk to the ball.

For the ground-floor east hall, feed `camera_rail --otherworld-east-hall
--head` the `otherworld-east-hall`, `otherworld-south-return` and
`otherworld-classroom-door-3`, `-5` and `-6` traces. Enable
`SH_CAMERA_TRACE=1 SH_CAMERA_HEAD=1 SH_CLASSROOM_WALK=1`.
Run `otherworld-east-landing-door` to cross the unlatched enclosure
door twice. Check both directions with `camera_chase --otherworld-east-door`.
Split the trace at the two road -1 records in map 5, room 12.

The `otherworld-east-upper-stair` and `otherworld-east-basement-stair`
replays cross their stair triggers both ways. Feed `camera_chase
--otherworld-east-stair` the segment beginning with `East stair return`
in each trace. The comparator measures the initial warp, walking
and settling on the enclosed landing.

For an upstairs door probe, run `camerawall` with `SH_CAMERA_POSE`
set to the source pose and `SH_DOOR_ARRIVAL` set to the destination
room, X, Z, heading and required unlock flag. Use zero for a door
without a prerequisite. To enter the upstairs north hall from the
west, set `SH_CAMERA_POSE='6 30 -397311 289996 1024 0'` and
`SH_DOOR_ARRIVAL='33 -138035 784384 1024 0'`. Enable
`SH_CAMERA_TRACE=1 SH_CAMERA_HEAD=1` and compare stderr with
`camera_rail --otherworld-upper-north --head`. Equivalent options
select the upper south, east and west destinations. Use the original
room numbers and the source and arrival points from MAP1_S03.

For a doorway without a rail, use the same probe and pass stderr to
`camera_chase --arrival map room camera.dat trace.log`. This checks
the landing camera, chase eye and the watch target at the recorded
PS1 eye position. For a Library Reserve road change, run `camerawall`
with `SH_CAMERA_POSE='6 37 -410000 573300 1024 0'` and
`SH_CAMERA_WALK=1 SH_CAMERA_TRACE=1`. Then pass the segment beginning
at VBlank 2716 to `camera_chase --follow 6 37`. This starts from
the original camera state just before the switch from road 32 to 31.

Run `camera_chase --otherworld-upper-east-stair` on the portion of
the `otherworld-east-upper-stair` trace from `East stair arrival`
to `East stair return`. For the upper west staircase and roof return,
use `--otherworld-upper-west-stair` with the MAP1_S03 room 30 segment
that begins after arriving from the lower or roof staircase.

For the ground-floor west hall, use `camera_rail --otherworld-west-hall
--head` with `otherworld-slot-use`, `otherworld-west-north-latch`,
`otherworld-restroom-roundtrip`, `otherworld-mens-restroom-return`
and teacher door routes 4, 5 and 8. Run `camera_chase --otherworld-west-stair`
on the `otherworld-west-stair` trace starting with the first map 5
road record after the descent from map 6.

Use `camera_rail --otherworld-south-hall --head` with the
`otherworld-south-hall` replay. For direct arrivals use
`SH_CAMERA_TRACE=1 SH_CLASSROOM_WALK=1` and trim each trace to the
destination after its loading record (road -1). The
`otherworld-reception-return` destination is map 5 room 13. The
`otherworld-reception` and `otherworld-slot-return` destinations
are room 8. Teacher door routes 1, 2 and 7 enter room 6, and
routes 3 and 6 enter room 7. Run `camera_chase --arrival 5 ROOM`
on each destination.

Enable `SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1` for
`otherworld-teacher-phone` and `otherworld-slot-use`. Repeat the
phone test with `SH_PHONE_SKIP=1`. Run `camera_chase --scene-warp
5 7` for the two phone traces and `--scene-warp 5 8` for the card.
The comparison seeds the warp with the final manual eye and the
last automatic heading. The watch comparison uses the recorded
character bottom, including the cutscene border's elevation offset.
The phone fixture also walks and turns after control resumes.

For the roof, run `otherworld-roof-roundtrip` with
`SH_CAMERA_TRACE=1 SH_ROOF_WALK=1`. Split the stderr trace at each
door or stair load. Run `camera_chase --arrival 6 40` on the two
roof staircase arrivals and `--arrival 6 41` on the roof segment.
The latter checks both directions of the switch between roads 60
and 61. The comparator recognizes original VBlank captures
that interrupt a target update by finding the matching completed
eye sample. For the valve, run `otherworld-roof-valve` with
`SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1` and repeat with
`SH_ROOF_NO_BALL=1`. Use `camera_chase --scene-warp 6 41`
to check the return from the turn view.

For the Otherworld boiler camera, run `camerawall` with
`SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1 SH_GATE_CAMERA=1` and
`SH_CAMERA_POSE='5 3 221183 -70451 3072 0'`. The replay operates
both gate controls and walks through the open gate in both directions.
Run `camera_chase --boiler-gate` on its complete trace to compare
the timed eye movement, both returns to the automatic road and
the fixed-angle switches. To check the road through the inner room
from the other side of a closed gate, use `SH_CAMERA_WALK=1` with
`SH_CAMERA_POSE='5 2 233500 -244121 1024 90'`, and compare the
result with `camera_chase --arrival 5 2`.

Run `otherworld-east-basement-stair` with `SH_CAMERA_TRACE=1`.
Compare the descent segment beginning at `East stair arrival`
with `camera_chase --arrival 5 3`. For the storage doorway, use
the `camerawall` probe with `SH_CAMERA_POSE='5 3 221183 -93388 3072 0'`
and `SH_DOOR_ARRIVAL='1 91750 -236748 3072 0'`. Use
`camera_chase --arrival 5 1` on the arrival segment. The two
basement return rails use `camera_rail --otherworld-basement --head`.
Capture them from the storage room with
`SH_CAMERA_POSE='5 1 91750 -236748 1024 0'` and
`SH_DOOR_ARRIVAL='3 221183 -93388 1024 0'`, or from the boiler
room with `SH_CAMERA_POSE='5 2 257229 -244121 1024 0'` and
`SH_DOOR_ARRIVAL='3 221183 -70451 1024 0'`. Enable
`SH_CAMERA_TRACE=1 SH_CAMERA_HEAD=1` for both.

The `otherworld-classroom-entry`, `otherworld-classroom-transfer`, and
`otherworld-classroom-exit` fixtures seed three independent approach
poses. They verify points 69, 78 and 73, respectively. Run each in a
separate scratch directory to retain its arrival capture.

Run `otherworld-classroom-door-1` through `otherworld-classroom-door-8`
to verify all door directions. Door 4 enters the north classroom
through its southern door. Doors 5 and 6 return to the hallway
through the southern and northern doors respectively. Door 7 crosses
back from the south classroom. Door 8 enters the south classroom from
below the barrier. Set `SH_CLASSROOM_WALK=1` with door 1 or 2 for a
longer gameplay segment with two forward steps and a turn. Count
changes in the drawing buffer after trimming 30 VBlanks at each end.

The `otherworld-south-hall` and `otherworld-south-return` replays cross
points 64 and 48 in opposite directions and sample their settled views.
Set `SH_CLASSROOM_WALK=1` with `otherworld-south-hall` to extend the run.
The `otherworld-locker-east` and `otherworld-locker-west` replays start
with the hall centreline aligned with each locker bank. They hold Up
for 110 VBlanks and log the Q12 pose and camera at every VBlank.

The `otherworld-reception` and `otherworld-reception-return` replays
cross points 50 and 53. The `otherworld-slot-inspect` replay approaches
point 26 from its reception side, uses the action button and dismisses
the messages twice. It logs state changes in the original inspection and
captures both angles from event 10. The event uses `RECEPDR1.TIM` and
`RECEPDR2.TIM` with MAP1_S02 messages 23, 25, 26 and 27.

The `otherworld-slot-use` replay starts at point 26 with the card in
the private Continue slot. Once the original facing check registers the
item, the frontend uses the engine's item selection field. Event 11 logs
the animation and unlock sequence. The replay requires flag 1207, one
Picture Card after use, and the original crossing into room 11.

Use `otherworld-slot-return` to capture the return from west hall through
the unlocked door. `otherworld-west-barrier` walks north from z=56 m in
MAP1_S02 room 11 and records the settled contact in row 470. Count buffer
changes after trimming the first and last 30 gameplay VBlanks.
`otherworld-restroom-entry` uses point 81 and verifies the arrival in
MAP1_S03 room 4. Set `SH_PSX_PRECACHE=1` to use the core's disc precache
option when the asynchronous disc reader stalls.

Use `otherworld-restroom-roundtrip` to cross all four doors at points
81, 9, 58 and 10 and capture the arrivals. Set `SH_RESTROOM_DARK=1` to
turn off the flashlight at the start and verify that it stays off across
the overlay changes. The `otherworld-restroom-stall`,
`otherworld-restroom-aisle` and `otherworld-upper-west-barrier` replays
trace movement and camera poses around the stall, along the sink aisle
and up to the upstairs barrier.

For the two fixed-angle road switches in each women's restroom,
run `camerawall` with `SH_RESTROOM_ROADS=1 SH_CAMERA_TRACE=1`
and `SH_CAMERA_POSE='5 4 93675 81510 3072 0'`. Repeat with
overlay 6. The replay walks around the stall partition and returns
to the door. Use `camera_chase --follow 5 4` and
`camera_chase --follow 6 4` on the corresponding stderr traces.

Run `camerawall` with `SH_SHOTGUN_CAMERA=1 SH_CAMERA_TRACE=1
SH_CAMERA_RETURN=1 SH_CAMERA_POSE='5 5 76751 245760 3072 0'` for the
men's stall. The replay opens the stall, takes the shotgun and
verifies six loaded shells. Use `camera_chase --scene-warp 5 5`
to compare the return to road 35 and the switch to road 36.

For the locker camera, build the comparison on the host.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource diagnostics/locker_camera.c source/camera.c source/locker_camera.c -lm -o "$scratch/locker_camera"
```

Run `camerawall` with `SH_CAMERA_TRACE=1 SH_LOCKER_APPROACH=1` and
`SH_CAMERA_POSE='6 38 -230195 70450 0 0'`. Compare its stderr
with `locker_camera camera.dat trace.log 0`. This checks the
unopened aisle, both shots around the far locker, and the road warp.
For the events, set `SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1 SH_LOCKER_CAMERA=1`
with `SH_CAMERA_POSE='6 38 -242606 74956 1024 0'`. Repeat with
`SH_LOCKER_CAMERA_SKIP=1`. The fifth and sixth CSV fields contain
the room and event IDs. Use the gameplay interval after event 12
and before event 13 with story flags `1`. Use the gameplay interval
after event 14 through the return to the entrance with flags `3`.
Trim stderr to the corresponding frame ranges before comparing.

The `otherworld-teacher-door-1` through `otherworld-teacher-door-8`
replays capture paired crossings at points 83/87, 84/88, 86/91 and 89/92.
They seed the completed call flag to isolate the door crossings. Run
`otherworld-teacher-phone` to trigger the call, advance the message and
verify that Harry regains control with both story flags set. Set
`SH_PHONE_SKIP=1` for the Start-button skip route. Lines prefixed with
`call,` record the event age, step, Harry's X and Z, yaw, animation
position in Q12, the camera eye and look-at positions, and projection.
The replay also captures the return camera and records the desk
visibility and subtitle transitions. In the full run, pages 32–34 start
at ages 936, 1122 and 1305. Pages 35 and 36 start at 1603 and 1744.
The original call uses XA bank 2 starting at relative sectors 0 and 1.
Their EOF markers are at the 554th sector of file 10 channel 0 and the
462nd of file 10 channel 1, respectively.

The `otherworld-west-north-latch` fixture starts just inside point 80,
opens the latch and crosses to the north hall. It then returns through
point 56 and checks flag 1181 and both arrival poses. The original
doors play sound pair 13.

Use `otherworld-north-west-locked` to approach from the north side with
the latch closed. It checks the refusal and logs the jamb contact.
The `otherworld-north-west-walk` fixture starts at the arrival point
facing east and records the hallway walk for frame pacing.

The `otherworld-storage-ball` fixture enters through point 58, walks to
the pile near points 33 and 34, declines and accepts the pickup, then
returns through point 61. It checks flag 110 and inventory item 99 and
captures both arrivals and the full pickup prompt.

Set `SH_CAMERA_WALK=1` with `camerawall` and `SH_CAMERA_POSE` to hold
Up for 230 gameplay VBlanks and sample the settled contact. For the
three locker banks outside the music room, use map 4, room 31,
X = -204390 and yaw = 3072. The Z values 187597, 227328 and 253542
give X stops -207269, -207271 and -207237 respectively. Use map 3,
room 13, pose 540672/81920/3072 for the double doors west of the
infirmary. The PS1 stops at X = 535387.

The `otherworld-west-stair` fixture walks from MAP1_S02 room 11 through
point 95 without an action button. It checks the arrival in MAP1_S03 room
30, turns around and walks back through point 71. Lines prefixed with
`stair,` report stage, age, map, room, Q12 X/Y/Z, yaw and camera eye and
look-at positions. The first settled arrival is (-413696, 3728, 316620)
and the return is (237568, -2848, 303104), both facing east. Keep both
captures local.

The `otherworld-roof-roundtrip` fixture crosses MAP1_S03 points 72 and 7
and the paired roof doors at points 5 and 6. It starts in room 30 and
reaches rooms 40 and 41 using pad input. The `roof,` lines report each
stage's room, Q12 position and heading. Four local captures show the
stair, roof, stair return and second-floor return cameras.
Set `SH_ROOF_WALK=1` to walk around the tank to the valve and return.
This adds a settled valve view and a longer pacing sample in room 41.
The west-side tank and north railing approaches also use `camerawall`
with `SH_CAMERA_WALK=1`. Use map 6, room 41, X/Z -81920/-45056 and
yaw 2048 (tank) or 0 (railing). Their Z stops are -47913 and -40538.

Use `otherworld-roof-key` to examine the hanging key at point 17 and
verify flag 112. The `otherworld-roof-ball` fixture equips inventory
item 99 when its facing check succeeds at point 20 and verifies flag 111.
The `otherworld-roof-valve` fixture starts at point 21 with both flags
set, accepts the prompt and checks flag 113. Run each in its own private
directory. The reference runs completed their scripted interactions in
329, 319 and 1,625 VBlanks respectively. Set `SH_ROOF_NO_BALL=1`
with the valve route to reproduce the wrong-hole message. That branch
completed in 1,321 VBlanks with flag 113 clear. The `roof-motion,` rows
include both live animation clocks and keyframes. The two short
interactions settle at frame 917 and rise through frame 929.
Keep the captures and saves local.

The `otherworld-teacher-south-wall` and `otherworld-teacher-north-wall`
fixtures walk north across the south room and the east side of the north
room. The settled PS1 Z coordinates are 438626 and 598378 in Q12.
Use gameplay ages 185 through 541 to sample render intervals before the
walls stop movement.

The `otherworld-picture-card` fixture starts at point 29 in room 19.
It declines and accepts the pickup through the original prompts,
checking flag 93 and the count of inventory item 85.

The two classroom streams are `SU0302` and `SU0301`. In `SU0302`,
`SU2FC11` CLUT 2 uses indices 0 and 15 for transparency within
U 208–255 and V 0–127. Rekey that tile locally before choosing the
page's common transparent index. The inspection model is `UNQ55.TMD`
with CLUT 7 from `TIM01.TIM`.

The `otherworld-lobby-kit` and `otherworld-lobby-ammo` routes decline
and accept the bench pickups in room 15. They verify the original
flags and inventory counts. The `otherworld-lobby-fan` route walks
against the end of the alcove, then captures both warning pages.
Keep the generated captures in the private scratch directory.

The `camerawall` route seeds Q12 X/Z (586000, 78800), facing 0, in the
southern hallway. It waits 150 gameplay VBlanks and captures the camera
and frame for comparison with the native chase camera. Keep these
captures in the private scratch directory.

Set `SH_CAMERA_POSE="3 13 586000 78800 0 70"` for a per-VBlank trace.
The fields are map, room, Q12 X/Z, heading and signed turn duration in
VBlanks. Keep the reference stationary through VBlank 150. Positive turn
durations hold Right and negative durations hold Left. The two local
captures give the views at VBlanks 150 and 300. Each `cam` row records the
player's XYZ and heading, camera XYZ and look target XYZ in that order.

The `labroute` replay starts in the upstairs east hallway without either
medallion. It uses point 52 to enter room 33, crosses the upstairs north
hall, and uses point 45 to enter chemistry lab room 34. It turns at the
lab entrance and uses points 49 and 42 to return. All four crossings log
the world position, camera and pose. Count buffer changes within each
uninterrupted gameplay segment for frame pacing.

The `labbench` replay faces east from the lab's west aisle. It records
the pose after 120 idle VBlanks and again after 180 VBlanks holding Up.
Compare the stop against the native lab cylinder contacts.

The `equipment` route starts in the upstairs north hall. It enters the
equipment room through point 46 and returns through point 50. It records
both door poses and captures both rooms once the view settles.

The `chemical` route starts in the equipment room facing the Chemical.
It exercises the original MAP1_S01 event 5, declines once and then
accepts. Stderr reports pickup steps, model expansion and the inventory
count. Success requires the pickup flag and one Chemical only after
acceptance. A third interaction verifies that the empty shelf has a message
and keeps the item count unchanged.

The `statue` and `statue-skip` routes start in the lab with one Chemical.
The digital pad opens and dismisses the hand inspection. Once the original
facing test registers the Chemical, the frontend supplies the selection to
the map event router. This fixture exercises the map callback directly.
It checks flag 74, verifies that the Chemical remains in inventory, and uses
the pad to decline and accept the gold medallion. The skip variant presses
Start during the pour. The capture names and log indicate the sampled steps.
Set `SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1` for both routes to record the
scripted shot and the first automatic road. Extract the `vc` lines from
the line announcing step 9 up to the first Gold attempt. Compare these
segments with `camera_chase --scene-warp 4 34 camera.dat full.log skip.log`.

The `tower-use-gold` and `tower-use-silver` modes seed both medallions beside
one receptacle. After the original facing test registers the item, the
fixture supplies the selection, records the placement and exercises the
filled-slot inspection. Both items remain present and the boiler stays off.

## Camera road comparison

Generate the local data from the verified CUE. Set `SH_CAMERA_TRACE=1` and
run `walk`, `stairs`, `courtyard`, `otherworld-restroom-roundtrip` and
`otherworld-east-hall` in separate private directories. Capture stderr
to each route's `run.log`. The linear log records the overlay, room,
character position and headings, nearest-enemy status, selected road
index, eye position and watch point from `vcWork`.

Compile the comparison against the production camera module. Pass the
`walk` log first so the stationary music-room camera comparison uses the
dedicated turn and walk route.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -I"$prod/source" \
    "$prod/source/camera.c" "$diag/diagnostics/camera_roads.c" -lm -o "$scratch/camera-roads"
"$scratch/camera-roads" "$prod/dist/sh1dsi/camera.dat" \
    "$scratch/walk/run.log" "$scratch/stairs/run.log" "$scratch/courtyard/run.log" \
    "$scratch/otherworld-restroom-roundtrip/run.log" "$scratch/otherworld-east-hall/run.log"
```

## Native checkpoint recovery

From the production checkout, run the host fixture using the diagnostics
worktree path. It creates a legacy slot, writes new-format slots with the
statue and inventory flags, and checks recovery from every partial record.

```sh
prod=$PWD
diag=/path/to/diagnostics-worktree
scratch=$(mktemp -d)
cc -std=c11 -Wall -Wextra -Werror -I"$prod/source" "$prod/source/checkpoint.c" \
    "$prod/source/inventory.c" "$diag/diagnostics/checkpoint.c" -o "$scratch/checkpoint"
(cd "$scratch" && ./checkpoint)
```

The `clock-passage` route starts from a private Continue slot with the boiler
powered. Harry uses the courtyard entrance, walks against the sealed interior
door, dismisses the message and descends the ladder. The trace includes the
door and hatch stops, the ladder callback duration and the restored passage
pose. Four private PPM captures cover entry, the door notice, the ladder and
the settled passage view. Run it with the same arguments as `school`.

Set `SH_CAMERA_TRACE=1` for the `clock-return-south`,
`clock-ascend-north` and `clock-return-far` replays. Compare
the two fixed tower eyes, watch coordinates and rendered aim.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource diagnostics/tower_camera.c source/camera.c -lm -o "$scratch/tower_camera"
"$scratch/tower_camera" dist/sh1dsi/camera.dat "$scratch/clock-return-south.log" "$scratch/clock-ascend-north.log" "$scratch/clock-return-far.log"
```

The `clock-return-south` and `clock-ascend-north` variants walk the length
of the passage and exercise the two exits. Both trace the far stop and
capture the original ascent camera. The south route also walks back and
records the near stop. Each route checks the destination room and pose.

The `clock-return-far` variant goes through room 21's hatch and checks
the landing at the north end of room 22. `clock-enter-otherworld` uses
room 21's outer door and waits for the Otherworld courtyard cutscene to
restore control. Both trace the far tower camera and wall stops.

For the passage camera handoffs, set `SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1`.
Use `clock-return-south` to traverse both roads and return to the
south ladder. Use `clock-return-far` with `SH_PASSAGE_WALK=1` to walk
south after the north descent. For the south replay keep the first
room 22 descent event and the walk before the ascent. For the north
replay start at the final descent event from the far tower. The
CSV identifies event 15 in room 22. Pass each corresponding stderr
range to `camera_chase --scene-warp 3 22 camera.dat`.

The Otherworld trace reports the intro steps and XA voice IDs and checks the
position when Harry regains control. The full route captures each dialogue
view. Use `clock-skip-otherworld` to send Start during the first dialogue event and
check the original skip pose.

The `clock-otherworld-light` route plays the full intro, switches the
flashlight off and on with Circle, then turns right and walks forward.
Stderr reports the applied environment and lamp values. The five
`reference-otherworld-light-*.ppm` files show the initial lit view, the fog
with the flashlight off, the relit view, the turn and the new position.

## Camera tracking and combat fixtures

Use the same local USA 1.1 reference frontend and disc as the road
selection checks. Set `SH_CAMERA_TRACE=1` for the `camerawall` probes.
The Upper North Hall walk uses `SH_CAMERA_WALK=1` and
`SH_CAMERA_POSE='4 33 -128000 784384 1024 0'`. The reverse walk uses
`SH_CAMERA_POSE='4 33 -70000 784384 3072 0'`. For a stationary turn,
unset `SH_CAMERA_WALK` and use `SH_CAMERA_POSE='4 33 -102400 784384 1024 62'`.
For search and release at the same position, use
`SH_CAMERA_POSE='4 33 -102400 784384 1024 95'` and
`SH_CAMERA_MOTION=view`. The `split-head-search` mode prepares a private
arena slot and replays the original fight's search control.

Set `SH_ARENA_CAMERA=1 SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1` for
`split-head-search` to start at the original arena entrance and
finish the fire introduction. Add `SH_ARENA_SKIP=1` for the Start
handoff. Both runs walk, turn and hold Search. Compare their chase
updates with `camera_chase --arena-intro-full` and
`camera_chase --arena-intro-skip`, and their enemy-adjusted
watch targets with `camera_enemy`.
For both Gordon house entrances, set
`SH_CAMERA_TRACE=1 SH_RESTORED_ENTRY=1 SH_CAMERA_WALK=1`
and run `camerawall` with `SH_CAMERA_POSE='10 38 459980 1214464 1024 0'`
from the yard and `SH_CAMERA_POSE='10 38 520602 1216512 3072 -8'`
from the street. Compare both logs with `camera_chase --arrival 10 38`.
The west walk crosses from road 89 to 87 and the east walk from
fixed road 85 to road 86.

To replay the collision seam from both sides with the same options, set
`SH_CAMERA_POSE='10 38 481000 1216512 1024 0'` and then
`SH_CAMERA_POSE='10 38 502000 1216512 3072 0'`. The player crosses
X=491520 in both traces. Run the synthetic converter check with
`PYTHONPATH=tools python3 diagnostics/sector_seams.py` from the
diagnostics worktree.

For the Equipment Room fixed-angle crossings, set `SH_CAMERA_WALK=1`
and run `camerawall` with `SH_CAMERA_POSE='4 35 -412000 415900 2048 0'`
going north and `SH_CAMERA_POSE='4 35 -412000 403500 0 0'` going south.
For the music-room switch from fixed angle to chase, use the same probe
with `SH_CAMERA_POSE='4 39 -417792 95437 2048 0'` at the door and
`SH_CAMERA_POSE='4 39 -418300 98100 2048 0'` from farther back.
Run the frontend in `equipment` mode with `SH_CAMERA_TRACE=1` to
capture the first camera update at the actual Equipment Room spawn.
The same equipment trace and a `labroute` trace with `SH_CAMERA_TRACE=1`
cover all three Upper North Hall rails and two handoffs back to chase.
Set `SH_LAB_RETURN_WALK=1` for `labroute` to keep walking after the
return through the East Corridor door and capture its chase handoff.
Run `north` with `SH_CAMERA_TRACE=1` for the normal-school North Hall.
The replay takes the courtyard door, walks into the hall to release
the rail and comes back through the same door.
Set `SH_COURTYARD_RETURN_WALK=1` for the north-side courtyard rail
and chase handoff. Use the `courtyard` replay with `SH_CAMERA_TRACE=1`
for the south-side rail and the turn after release.
For the South Hall, run `courtyard` with `SH_CAMERA_TRACE=1` and
`SH_SOUTH_HALL_RETURN_WALK=1`. Harry keeps walking and turns after
he comes in from the courtyard. Run `infirmary` with
`SH_CAMERA_TRACE=1` for the arrivals from the First Floor and
infirmary. The South Hall fixture checks the rail position and
chase handoff with the same tolerances as the other rooms.
Set `SH_CAMERA_HEAD=1` alongside `SH_CAMERA_TRACE=1` to record
Harry's camera head position and matrix, animation state and the
original roll targets. Pass `--head` to compare the animated look
target, angles and roll alongside the position and handoff.

Run these commands from the diagnostics worktree. Store binaries and
reference logs in a local scratch directory.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource diagnostics/camera_chase.c source/camera.c -lm -o "$scratch/chase"
"$scratch/chase" dist/sh1dsi/camera.dat "$scratch/east.log" "$scratch/west.log" "$scratch/turn.log"
"$scratch/chase" --equipment dist/sh1dsi/camera.dat "$scratch/north.log" "$scratch/south.log"
"$scratch/chase" --equipment-entry dist/sh1dsi/camera.dat "$scratch/equipment-entry.log"
"$scratch/chase" --music dist/sh1dsi/camera.dat "$scratch/music-arrival.log" "$scratch/music-return.log"
"$scratch/chase" --arrival 4 34 dist/sh1dsi/camera.dat "$scratch/lab-east.log" "$scratch/lab-west.log"
"$scratch/chase" --arrival 4 35 dist/sh1dsi/camera.dat "$scratch/equipment-north.log" "$scratch/equipment-south.log"

cc -std=c11 -O2 -Wall -Wextra -Werror -Isource diagnostics/camera_rail.c source/camera.c -lm -o "$scratch/rail"
"$scratch/rail" dist/sh1dsi/camera.dat "$scratch/labroute.log" "$scratch/equipment-entry.log"
"$scratch/rail" --east dist/sh1dsi/camera.dat "$scratch/labroute-return-walk.log"
"$scratch/rail" --north dist/sh1dsi/camera.dat "$scratch/north.log"
"$scratch/rail" --courtyard dist/sh1dsi/camera.dat "$scratch/courtyard.log" "$scratch/north.log"
"$scratch/rail" --south dist/sh1dsi/camera.dat "$scratch/courtyard-south-hall.log" "$scratch/infirmary.log"
"$scratch/rail" --south --head dist/sh1dsi/camera.dat "$scratch/courtyard-head.log" "$scratch/infirmary-head.log"

python3 diagnostics/map_transitions.py "$CUE" dist/sh1dsi/transitions.dat \
    --interactions dist/sh1dsi/interactions.dat

cc -std=c11 -O2 -Wall -Wextra -Werror -Isource diagnostics/camera_aim.c source/camera.c -lm -o "$scratch/aim"
"$scratch/aim" "$scratch/turn.log" "$scratch/search.log"

cc -std=c11 -O2 -Wall -Wextra -Werror -Isource diagnostics/camera_enemy.c source/camera.c -lm -o "$scratch/enemy"
"$scratch/enemy" dist/sh1dsi/camera.dat "$scratch/split-head-search.log"

cc -std=c11 -O2 -Wall -Wextra -Werror -Isource -Idiagnostics/stubs diagnostics/combat.c source/combat.c -lm -o "$scratch/combat"
"$scratch/combat"
```

The transition check covers the original door sound pair indices in version 3.
The interaction check compares ten original positions, inward headings
and widths with the previous geometry. In DSi mode, check both
approaches to each drain, use the Rubber Ball through the touch inventory,
and turn the roof valve after examining the key. At the Otherworld boiler,
face each control from the east and check that it selects its own valve.
At the normal boiler, check the switch before placing the Moon, after
placing it, and once the boiler is running. The switch remains inactive
in the restored boiler room. Also dismiss the notices at the inside
clock-tower door and the Otherworld lobby fan. Facing away should keep
the player in free movement.

Run `camerawall` with `SH_HANDGUN_FIXTURE=1` and
`SH_CAMERA_POSE='4 39 -409605 81765 1024 0'` to record the handgun's
aim, firing and reload timeline. The fixture seeds two
loaded rounds, 18 spare rounds and the equipped handgun into a
private Continue slot. It holds the original R2 and Cross inputs.
Use `SH_RIFLE_FIXTURE=1` in place of the handgun flag with
`SH_CAMERA_POSE='3 13 586000 78800 0 0'` for the rifle trace.
The `hg` columns use the same layout with item 161 and six in reserve.

For the Hyper Blaster use the same pose with only `SH_HYPER_FIXTURE=1`.
The `beam` rows report age, item, equipment, animation status and key.
The `voice` rows identify sound 1299 for each tap or held pulse.

Use `SH_MELEE_ITEM=130` or `133` with the same pose to sample startup,
tap, hold and a second raise before power expires. The `power` rows give
age and Q12 timer. The `voice` rows track SFX 1300–1303. Add
`SH_DRILL_DIRECTION=1` for the drill's upper and lower clips.

For melee use the same camera pose with `SH_MELEE_ITEM` set to 128,
129, 132, 134 or 135 and omit the handgun flag. The `mg` rows report
age, item and equipment IDs, animation status, lower key, attack clip,
input variant, first and last contact keys and the three input latches.
The run ends after 580 VBlanks in the music room.

For comparison with the historical shotgun reader, set `old_assets` to
a short local directory with the pre-v36 SHWG shotgun.dat generated by
the f10dba4 converter. The current reader uses SHW2. The same fixture
checks the five non-powered melee profiles on tap, hold and follow-up,
including a moving character, interrupted state and PCM release.

```sh
git show 38bd41b:source/shotgun.c > "$scratch/shotgun.c"
git show 38bd41b:source/shotgun.h > "$scratch/shotgun.h"
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource -Idiagnostics/stubs -I"$scratch" \
  diagnostics/firearms.c "$scratch/shotgun.c" source/firearm.c source/melee.c source/weapon.c source/audio.c source/inventory.c -o "$scratch/firearms"
"$scratch/firearms" dist/sh1dsi "$scratch/handgun.log" "$old_assets"
```

For the two normal-school courtyard Grey Children, run `camerawall` with
`SH_ENEMY_FIXTURE=1` and `SH_CAMERA_POSE='3 23 -80691 -275456 0 0'`.
The fixture sets the original alive bits and holds Up from age 150 through
359. The `npc` columns are age, actor slot, type, authored spawn slot,
control state, step, animation status, X/Y/Z, yaw, keyframe, speed and health.
On Normal the two type 8 actors in spawn slots 2 and 3 pursue Harry and
use the leg grab and swipe. Set `SH_ENEMY_DIFFICULTY=-1` for Easy to see
only slot 2. On Hard (`SH_ENEMY_DIFFICULTY=1`), both have 600 HP. On
Normal, `SH_ENEMY_DEFEATED=2` clears bit 2 in the Continue slot and
only slot 3 spawns. Keep the trace and capture private.

The actor loader fixture checks malformed animation and mesh streams,
allocation replacement, and fixed-point skinning. Its optional fixture
takes the private Grey Child model and all original animation keyframes.

```sh
python3 diagnostics/grey_child_model.py "$CUE" "$scratch/greychild-model.dat"
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource diagnostics/actor_asset.c \
  source/actor_asset.c source/actor_pose.c -o "$scratch/actor_asset"
"$scratch/actor_asset" "$scratch/greychild-model.dat"
```


For a native notebook replay, seed an empty private directory with the
current production writer.

```sh
mkdir -p "$scratch/enemy-notebook"
cc -std=c11 -O2 -Wall -Wextra -Werror -I"$prod/source" "$diag/diagnostics/enemy_notebook.c" \
  "$prod/source/checkpoint.c" "$prod/source/inventory.c" -o "$scratch/enemy_notebook"
(cd "$scratch/enemy-notebook" && ../enemy_notebook .)
```

Copy that notebook into the virtual DLDI card alongside the converted
assets. Boot the production ROM in melonDS DSi mode, load slot one and
overwrite it at the infirmary notebook. Cold boot and load slot one
again. The second copy should be generation 2. The 180 bytes starting
at file offset 340 hold the same 45 alive masks in the two copies.
Overlay 3 bit 2 and overlay 44 bit 31 are clear. The fixture also has
Hard difficulty, 41 HP and magazines of 9 and 4 with the handgun equipped.

Set `SH_ENEMY_AUDIO=1` with the courtyard fixture to record new voice IDs,
SPU pitch and the most recent volume pair. The unarmed replay records
effects 1363, 1364 and 1366. Add `SH_HANDGUN_FIXTURE=1` for the separate
approach, aim and firing replay, which records effect 1365. The pitches
for effects 1363–1366 are 393, 871, 1043 and 884. The optional
`--encounter` argument to `grey_child_model.py` checks the converted bank
against those pitches and the authored spawn records.

From the production checkout, run the synthetic audio fixtures against
the production sources.

```sh
cc -std=c11 -Wall -Wextra -Werror -I"$prod/source" -I"$diag/diagnostics/stubs" \
  "$prod/source/audio_spatial.c" "$diag/diagnostics/audio_spatial.c" -lm -o "$scratch/spatial"
"$scratch/spatial"
cc -std=c11 -Wall -Wextra -Werror -I"$prod/source" -I"$diag/diagnostics/stubs" \
  "$prod/source/audio.c" "$diag/diagnostics/audio.c" -o "$scratch/audio"
"$scratch/audio"
```

In melonDS DSi mode, enter the courtyard from the south hall. Walk toward
the two actors and release the controls as the grab begins long enough
to hear the grab and swipe cues. In a separate run use the seeded
handgun notebook and shoot the remaining actor for the pain cue.
The SPU section in a local melonDS snapshot can verify the enabled
channel, timer and pan. Match its source address against the live
encounter bank and tone offset. Let the weapon lower before opening
the room inspector. Select the infirmary, check that the old bank
and its channel ownership have cleared, then select the courtyard
again. Keep snapshots and audio private.

Set `SH_ENEMY_SHAPES=1` in the same courtyard replays to record
`s_CharaCollision`, animation time and blend state. It also records
the original sine and cosine lookup values. Run both the unarmed
and handgun versions, then compare the private trace files against
the converted encounter from the production checkout.

```sh
cc -std=c11 -Wall -Wextra -Werror -I"$prod/source" -I"$diag/diagnostics/stubs" \
  "$prod/source/actor_collision.c" "$diag/diagnostics/enemy_shapes.c" -o "$scratch/enemy_shapes"
"$scratch/enemy_shapes" "$prod/dist/sh1dsi/courtyardenemies.dat" \
  "$scratch/normal/trace.log" "$scratch/armed/trace.log"
```

The comparison covers active walking, swiping, grabbing, holding,
recoil and falling, along with the relevant original blend states.
The original VBlank callback can interrupt an update after some of
the shape fields change. The fixture recognizes these cases when
the previous sample has the same shape or the next sample publishes
the rest of the shape at the same animation time and yaw.

Set `SH_ENEMY_MELEE=1` in the unarmed courtyard replay to capture
the PS1 swipe (attack 48) and leg grab (attack 49). The `melee`
lines record the gameplay VBlank, authored spawn slot, attack ID,
attack state, animation time, last checked time, hit flags, current
and saved yaw and pitch, and Harry's received attack ID. The next
six Q12 vectors are the current and saved attack origins, the two
most recent hit-line starts and their line vectors. They are followed
by Harry's position, box X and Z offset, box top and bottom, inner
radius, pending damage and the Grey Child's stride-dependent attack
offset. A hit flag of -1 indicates the attack reached Harry.

Capture the standard courtyard approach at
`SH_CAMERA_POSE='3 23 -80691 -275456 0 0'` on Normal, Easy and Hard.
On Normal, the starting positions `-74400 -263000` and
`-83400 -265000` exercise attack offsets two and three. An isolated
replay at `-78500 -258000` with `SH_ENEMY_DEFEATED=2` exercises
the other actor's leg grab. Use empty private directories for the
replays and keep the traces there.

```sh
cc -std=c11 -Wall -Wextra -Werror -I"$prod/source" -I"$diag/diagnostics/stubs" \
  "$diag/diagnostics/enemy_melee.c" "$prod/source/combat.c" "$prod/source/actor_pose.c" -lm -o "$scratch/enemy_melee"
"$scratch/enemy_melee" "$prod/dist/sh1dsi/courtyardenemies.dat" "$scratch"/*/trace.log
```

The fixture skips duplicate samples and samples captured between
publishing the animation time and completing the attack check. It
rebuilds blade aim from the converted skeleton and compares the
substep sweep against the completed PS1 contact flags. It also
exercises a hit between two misses, wall obstruction, a vertical
miss and grab early-out with synthetic data.


### Restored school lobby

Record `SH_CAMERA_TRACE=1` with `camerawall`, then compare stderr
with `camera_chase --arrival 9 14 camera.dat`. For the South Hall
door use `SH_CAMERA_POSE='9 13 573440 77004 2048 0'` and
`SH_DOOR_ARRIVAL='14 409600 93389 2048 139'`.

For the street doors set `SH_RESTORED_ENTRY=1` to seed the story
state. Use `SH_CAMERA_POSE='10 27 -1173914 -740556 3072 0'`
with `SH_DOOR_ARRIVAL='14 405913 68403 0 140'` for the west door.
Use `SH_CAMERA_POSE='10 27 -1173914 -734003 3072 0'` with
`SH_DOOR_ARRIVAL='14 413286 68403 0 141'` for the east door.

For both road switches, unset the door and story probes and
set `SH_CAMERA_WALK=1`. Walk north from
`SH_CAMERA_POSE='9 14 407600 76000 0 0'` and south from
`SH_CAMERA_POSE='9 14 407600 90000 2048 0'`.


### Old Town streets and Gordon yard

Run `camerawall` with `SH_CAMERA_TRACE=1 SH_RESTORED_ENTRY=1 SH_DOOR_MAP=10`.
Set `SH_CAMERA_WALK=1` for both school exits to walk up the ramp after
the door. Leave it unset for the other entrances to walk and turn.

| Entrance | `SH_CAMERA_POSE` | `SH_DOOR_ARRIVAL` |
| --- | --- | --- |
| West school exit | `9 14 405914 68812 2048 0` | `27 -1173914 -740556 1024 140` |
| East school exit | `9 14 413286 68812 2048 0` | `27 -1173914 -734003 1024 141` |
| Yard from the alley | `10 26 -705998 -597504 1024 0` | `31 231014 1564672 1024 0` |
| Yard from the house | `10 38 459980 1214464 3072 0` | `31 265421 1546240 3072 914` |
| Street from the house | `10 38 520602 1216512 1024 0` | `2 -583270 -609894 1024 162` |

Compare with `camera_chase --arrival 10 ROOM camera.dat trace.log`.
Use original room 27 for the school ramp, 31 for the yard or 2 for the
street east of the house. The two yard cameras have fixed eyes and
moving watch targets. The comparison counts updates to those watch
targets when the eye stays in place.

Check coverage of the original roads across the converted outdoor
sectors from the diagnostics worktree.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource -shared -fPIC \
  source/camera.c -lm -o "$scratch/libcamera.so"
python3 diagnostics/street_camera_coverage.py dist/sh1dsi "$scratch/libcamera.so"
```

### Orridge Bridge control room

Run `camerawall` with `SH_CAMERA_TRACE=1 SH_RESTORED_ENTRY=1 SH_DOOR_MAP=10`,
`SH_CAMERA_POSE='10 33 792986 -385024 1024 0'` and
`SH_DOOR_ARRIVAL='40 -186368 1417216 1024 163'`. Set `SH_BRIDGE_CAMERA=1`
to walk around the furniture to the panel and back. Check the change
from road 95 to 94 and back with `camera_chase --arrival 10 40`.

### Balkan Church

Run `camerawall` with `SH_CAMERA_TRACE=1 SH_CAMERA_RETURN=1`,
`SH_CHURCH_DIALOGUE=1 SH_RESTORED_ENTRY=1 SH_DOOR_MAP=11`,
`SH_CAMERA_POSE='10 6 147456 -378675 2048 0'` and
`SH_DOOR_ARRIVAL='1 81797 51568 0 0'`. Add `SH_CHURCH_SKIP=1` for
the Start handoff or `SH_CHURCH_FILM=1` to include the entrance movie.
Both dialogue exits warp from the last CHRC frame to road 8.
Compare with `camera_chase --scene-warp 11 1`.

For the altar walk, run `camerawall` with
`SH_CAMERA_TRACE=1 SH_CHURCH_ALTAR=1` and
`SH_CAMERA_POSE='11 1 81920 90000 0 0'`. The trace holds the
authored shot close to the items, backs out and returns to road 7.
Run the same `camera_chase --scene-warp 11 1` comparison.

For the return to Bloch Street, keep `SH_CAMERA_TRACE=1 SH_CHURCH_ALTAR=1`
and use `SH_DOOR_MAP=10 SH_CAMERA_POSE='11 1 81797 51610 2048 0'`
with `SH_DOOR_ARRIVAL='6 147456 -378675 0 146'`. Compare against
`camera_chase --arrival 10 6`.


### Enemy texture slots

The host regression uploads three synthetic textures and palettes through
the production layout. It checks each slot after the other two uploads
and verifies rejection of invalid indices, lengths, and output pointers.

```sh
cc -std=c11 -Wall -Wextra -Werror -Isource -Idiagnostics/stubs \
  source/vram_layout.c diagnostics/enemy_texture_slots.c -o "$scratch/enemy-texture-slots"
"$scratch/enemy-texture-slots"
```

### Mixed enemy encounters

On the diagnostics checkout, link the production encounter dispatcher to
three synthetic species. The fixture checks authored slot order, a single
Harry grab owner, nearest visible firearm and camera targets, and rollback
after duplicate slots or a failed species load.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource -Idiagnostics/stubs \
  source/enemy.c source/combat.c source/camera.c diagnostics/enemy_encounters.c \
  -lm -o "$scratch/enemy-encounters"
"$scratch/enemy-encounters"
```

The same fixture can link as the ARM9 species registry in a private build
in place of `source/enemy_species.c`. It keeps the real Grey Child and
accepts diagnostic encounter types 201 and 202. Each diagnostic `SHEF`
needs a single spawn and one byte containing its type as the payload.
Use distinct spawn slots and place the two probes at different distances
from Harry in the courtyard. Both should draw as simple colored quads
using the second and third enemy texture allocations in Bank B. One handgun shot should update
only the nearest probe's hit bit in `fixtureHitMask`.

### Interrupting a field event

In the room inspector, press L+R+X during an active field event to enter
Game Over through the normal teardown. The inspector checks that the
active event ends and the persistent state, including Harry's pose,
stays the same until the notebook reload. Use the phone with its voice
playing, the restored-school bell once the map appears, and the bridge
with the span partway down. Before the notebook menu, the phone buffers
and channels should be gone, Bank D should be back in texture mode on
the landing, and both drawbridge loops should be stopped. The bridge
should still be powered and its span should be raised. A naturally
fatal courtyard attack from a low-health notebook is a separate path
that should lead back to the saved infirmary pose and health.

### Enemy textures alongside streamed scenery

In a private ARM9 build with the probe registry, declare three synthetic
encounter assets on the `SchoolStreet` descriptor. Start in the Bradbury
sector centred at x=-180 m, z=-219 m. It fills Bank D with 128 KiB of
scenery. All three probes should still draw and hold their texels in Bank B
at byte offsets 0, 32768 and 65536. Repeat a two-way sector crossing near
the front of Midwich, with the actors within range of the crossing.

From New Game, press A to inspect the piano and A again to enter its
keyboard view. The cursor should match the previous layout both at rest
and when moved right. Its sole sprite now uses Bank F.

### Otherworld courtyard camera handoff

Capture `clock-otherworld-light` with `SH_CAMERA_TRACE=1` and
`SH_CAMERA_RETURN=1`. This includes the manual camera updates before
Harry regains control. The host comparison uses the USA 1.1 camera
intervals and transfers the computed eye and velocity to road 54.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource \
  source/camera.c source/otherworld_camera.c diagnostics/otherworld_intro_camera.c \
  -lm -o "$scratch/otherworld-intro-camera"
"$scratch/otherworld-intro-camera" dist/sh1dsi/camera.dat "$scratch/trace.log"
```

On DSi, replay the far tower exit with and without Start. The full
intro should keep its eye and downward velocity when control returns.
The skip should use the road warp. Walking should work after both.

### Wall heights and combat obstruction

Build the host fixture against the current collision reader. The sloping
wall uses synthetic endpoints. The two ray heights, both ray directions,
and two movement heights exercise the same functions as the courtyard.
The fixture also checks a heightless edge.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource -Idiagnostics/stubs \
  source/collision.c diagnostics/wall_heights.c -lm -o "$scratch/wall-heights"
"$scratch/wall-heights"
```

With manifest version 10, rerun the normal courtyard with a grab and
escape, the Easy and Hard spawn checks, and the armed re-entry after
four handgun hits. The ordinary firearms and enemy sweep fixtures also
check the height passed to their obstruction callbacks.

### Fixed-point direction timing

Build `fixed_angle_bench.c` as the only ARM9 source in a private copy
of the standard DSi Makefile. Place `source/fixed_angle.h` next to it.
The app runs in DSi mode and displays timer ticks for both conversions
over 16,384 calls. The direction error is measured in 4096 units per
turn. Keep benchmark ROMs and emulator state outside Git.

### Roof valve pivot

Start the valve after examining the key drain and plugging the other
hole. Capture the top screen as RGB24 during the fixed opening shot.
`valve_red_pixels.py` prints the red-pixel count and bounding box. The
turning mesh should stay in the same region as the stationary wheel
near Harry's hands. Check again once the shot returns for closing.
Use captures only from the fixed valve shot because the middle of the
scene switches to the drain cameras.

Run `otherworld-roof-valve` with `SH_ROOF_SIGN=before` and then
`SH_ROOF_SIGN=after` to compare reading the sign before finding the key
and after flushing it. Each PS1 test reads the sign twice and verifies
that the map marker stays set. In DSi mode, inspect the sign twice in
each state and confirm that both readings return control without moving
the valve.
