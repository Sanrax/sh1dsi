# Silent Hill for Nintendo DSi

Native port in development using BlocksDS. Build with GNU Make and an installed
Wonderful Toolchain with BlocksDS 1.24.0.

```sh
make -j2
```

The output is `sh1dsi.nds`. Launch it in TWL mode from a DSi homebrew launcher
on console SD or from Pico-Launcher on DSpico. Physical boot testing is pending.
Development measurements and the upstream revision are in [port status](docs/PORT_STATUS.md).

Prepare local runtime data with Python 3.11 or later, FFmpeg on your PATH,
and the LZ4 shared library. Supply the CUE path and leave the original BIN
next to it. The converter verifies the entire track before reading named
files from the game's archive.

```sh
python3 tools/prepare_assets.py "/path/to/Silent Hill (USA).cue"
```

Run `make sdcard` after conversion. Copy the contents of `dist/` to the
card root. The directory includes the ROM and its local runtime data. Keep the
generated game data on your own devices. Rerun the converter when updating an
existing installation. Copy the generated manifest with the rest of the
`sh1dsi/` directory. Boot reports a missing or mismatched file by name.

The build starts with Harry standing at Midwich's piano. Up and Down walk forward and backward.
Left and Right turn him. Hold B with Up to run. Hold L to look ahead.
Hold L with Left or Right to sidestep, or press L and Down for a quick turn.
Tap Inventory on the bottom
screen during free play to examine items, use medicine or ready the shotgun.
To use a puzzle item, face its target and select Use from the inventory.
Press X to open the paper map. Up and Down scroll the page, L and R
change school floors, and X or B returns to the room.
Face the keys and press A to inspect the piano, then A again
to examine the keyboard. Move the cursor with the D-pad and
press A to strike a key. B backs out one view at a time. Solving the puzzle
starts the silver medallion cutscene. Start skips back to the room camera.
Walk up to the fallen medallion, face it and press A. Up and Down select a
reply. A confirms it and B declines. Accepting keeps the medallion in
inventory. Face the music-room door and press A to enter the
corridor. Turn back toward the same door to return, or follow the corridor
east and press A as you approach the double door. It leads to the adjoining
second-floor hallway. Follow it past the stair landing to the far double
doors to reach the upstairs north hall. Its two single doors lead to the
chemistry lab and equipment room. In the equipment room, go around the
near end of the central shelves and face the Chemical bottle on the west
shelf. Press A to inspect it and choose Yes to take it. In the lab, face the
hand on the bench. A inspects it and Select uses the Chemical if you have it.
Start skips the pour. After the hand opens, press A and choose Yes to take
the gold medallion. Walk onto the stair
landing in the second-floor hallway to reach the first floor, and turn back
up the stairs to return.
On the first floor, face the double
door on the western wall near the stairs and press A to unlock it. Dismiss the
message with A or B, then press A to enter the southern hallway. The door
stays unlocked. Walk west along the southern hallway and face
the single door on the south wall to enter the infirmary. Face the health
drink or first-aid kit and press A to inspect it. Choose Yes to take it or
press B to leave it. The double doors on the other side of the southern
hallway lead to the courtyard. Turn around and face those doors to return.
Cross the courtyard and use the opposite double doors to reach the north hall.
Face the clock tower door or either medallion slot and press A to inspect it.
With a medallion in inventory, face its matching slot and press Select to
place it. Inspect the clock again to see the new reading.
Take the first-floor stairs to the basement and face the boiler switch.
Press A to operate it. The silver medallion placement enables the switch.
Once the boiler is running, face the clock tower door and press A to enter.
The courtyard door is one-way. Walk to the hatch and press A to descend into
the passage. Face either ladder and press A to climb to its tower. Start skips
a climb once Harry starts moving. The far tower's outer door opens onto the
Otherworld courtyard. The arrival scene uses the original dialogue, and Start
skips it. Harry can walk the courtyard after the scene. Press Y to switch the
flashlight on or off. Cross the courtyard and face the north double doors.
Press A to enter the Otherworld north hall. Turn around and use the same
doors to return. The flashlight keeps its setting across both crossings.
The double doors straight across the hall lead to the north lobby. Inside,
face either supply on the benches and press A to inspect it. Accept or
decline it with the same controls as the infirmary pickups. Press A at the
far opening to read both pages of the fan warning. The lobby entrance
returns to the north hall. The single door immediately
right of the lobby double doors leads to the side hall. Walk across
the side hall to the single door on the same wall to reach the east
hall. Use either of the first two classroom doors on the east wall. Face
the card on the desk in the north classroom and press A to inspect it.
Pick it up, then use the door at the south end to cross into the next
classroom. Its southwest door opens onto the far side of the barrier.
Use the double doors across this section of the east hall to enter the
south hall. Follow the hall west and use the single door on the south
wall to enter reception. The same door returns to the hall. Face the slot
in reception's west wall and press A to inspect it. Press Select there
with the Picture Card in inventory. After the animation and message,
press A to go through the unlocked door into the west hall. Face the
nearby west-wall door and press A to enter the women's restroom. Leave the
restroom to reach the upstairs west hall. Returning through the same doors
takes Harry back to the first-floor west hall. The next two doors on the
west wall lead into the southern teachers' room. Cross that room and use
its north door to reach the northern teachers' room. Keep to the east of
the desk and chairs and leave by the east door near the far end to get
past the west-hall barrier. Facing the exit triggers the phone call
automatically. A or B advances Harry's final replies. Start skips the
scene. Once Harry is beyond the barrier, face the double doors on the
east wall and press A to unlatch them. Dismiss the notice with A or B,
then press A to reach the north hall. The doors stay unlocked in both
directions. Run the current asset converter to update the local data.

From those double doors, the next single door to the east leads to the
storage room. Walk to the pile at the far end, face the Rubber Ball, and
press A to inspect it. Choose Yes to take it or No to leave it on the pile.

Beyond the northern teachers' room, follow the west hall north and take
the steps on the left. Walk up to reach the second-floor west hall.
Turn back down the same flight to return to the first floor. For the
roof, step off the lower flight, turn south a short way along the
landing, and take the other westbound flight. Press A at the door at
the top to step onto the roof. The same door and stairs return to the
second floor. On the roof, walk around the tank and follow the railing to
the drains. Face either drain and press A to inspect it. Face the empty
pipe and press Select with the Rubber Ball to plug it. A or B closes the
inspection. After looking at the hanging key, face the valve beside
the tank and press A. Choose Yes to open it. With the pipe plugged, the
water releases the key. A second inspection shows the empty opening.
Return through the north hall to the Otherworld courtyard and find the
gutter east of the north doors. Face the key in the gutter and press A,
then choose Yes to take it.

From the upstairs west stair landing, turn toward the hall and walk south
along the east side of the landing. The east double doors lead to the north
hall. Across from them, take the northern single door into the west
classrooms. Follow the aisle south, then use the door near the southwest
corner to enter the next classroom. Its southernmost east door returns
to the far side of the broken floor. Cross to the double doors for the
south hall and follow it to the locker-room door on the south wall.
Circle the north end of the locker bank, then face the cat locker from
the west aisle and press A. A or B advances and closes the close-up.
Walk north along the west aisle to trigger the body scene. After it ends,
face the key beside the body and press A, then choose Yes to take it.
Backtrack through the west classrooms to the upstairs north hall. At the
easternmost door on the north wall, press A to use the Library Reserve Key.
Close the message, then press A again to enter. Follow the aisle to the
east door into the library. The library's south door opens onto the upper
east hall. The northern classroom door on the east wall uses the key from
the courtyard gutter. Press A to use it, close the message, and press A
again to enter. Take the south door into the next classroom, then use a
west door to reach the other side of the broken floor. Both upstairs east
hall double doors unlatch from inside the east hall. Descend to the
first-floor landing. The north door unlatches from this side, and the
south flight leads down to the Otherworld basement corridor.
The corridor connects the storage and boiler rooms. Face the ampoule or a
box of shotgun shells in storage and press A to inspect and take it. Face
either boiler valve and press A. Choose a direction with Up or Down, then
press A to turn it. Choose Stop or press B to leave the controls. The
passage clears when both hinged doors are open. Walk through the gate and
onto the lift to descend into Split Head's arena. Start skips the fire
introduction after it begins. Body shots make Split Head roar and switch to
its open-jaw attack. Time shotgun blasts for when the jaws open. This build
plays the boss collapse, arena fade, Alessa movie and the dialogue after
Harry wakes in the boiler room. Start skips the movie and can skip the
dialogue once the boiler room has faded in.
After the dialogue, face the key on the boiler-room floor and press A.
Choose Yes to take the K. Gordon key. The key is saved with the notebook.
Climb out of the basement to hear the church bell and see Balkan Church
marked on the Old Town map. Start skips the scene. The notebook remembers
that the church has been marked.
From the stair landing, unlatch the south-hall door and press A again to
pass through. Examine the directory on the hall desk with the K. Gordon
key to record the address. The next double door leads to the school lobby.
Each front exit has its own latch. Outside, follow Midwich Street south,
then Bradbury Street east and the alley north to Gordon's gate. Use his
key at the back door. From the house's east exit, follow Levin Street
south to Bradbury, then Bachman Road north to Bloch Street. Balkan Church
is east along Bloch Street. Press A at the doors. The first visit plays the
entrance movie and Dahlia's dialogue. Start skips the active scene. Walk
up the aisle and face the altar. Press A to inspect and take the Flauros,
then press A again to inspect and take the Drawbridge Key. The red save
pad near the entrance remembers both items.
From the church, continue east on Bloch Street to Orridge Bridge. Go
through the gap in the railing and follow the exterior stairs up to the
control-room door. Face the control panel and press Select to use the
Drawbridge Key. Confirm the switch to lower the span. The save pad is on
the desk behind the railing inside the room.
Keep clear of the closing jaws. After a game over, press A or B to advance
through the loss screens and return to the notebook loader.

The men's restroom is down the first-floor west hall, past the women's
restroom door when heading north from reception. Press A facing the closed
stall to open it. Step inside and face the shotgun on the floor to pick it up.
Hold R to ready the shotgun and press A to fire. Holding A continues firing.
Pulling the trigger with an empty shotgun reloads it if Harry has spare shells.

Face the notebook on the eastern desk and press A. A or B advances the first
visit’s message. Choose a slot with Up or Down, press A, then confirm. Left
or Right changes the confirmation choice. After saving, B returns to the room.
On a fresh boot, A loads the highlighted checkpoint and B starts at the piano.
The game keeps up to eleven slots in `/sh1dsi/` on the card containing the game
data. The notebook saves Harry's health, equipment, ammunition, pickups and
story progress, including the Picture Card door, west-hall latch and phone call.
Earlier development saves appear as “Old save version.” Start a new game with B
and choose whether to reuse an old slot the next time you save.
