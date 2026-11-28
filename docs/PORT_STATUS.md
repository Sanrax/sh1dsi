# Port status

## Playable route

The DSi build starts at the Midwich piano. Harry can solve the piano puzzle,
collect the silver medallion, reach the chemistry lab and equipment room,
and use the Chemical to obtain the gold medallion. The first-floor routes
reach the infirmary notebook, the basement boiler and the courtyard. Both
medallion slots, the boiler switch, the clock tower and the underground
passage work. Harry can cross into the Otherworld, watch or skip the arrival
scene, and use the flashlight.

The Otherworld route reaches reception via the north hall, side hall and
classrooms. The Picture Card opens the west hall. The restroom and west
stairs connect its floors. Harry can cross the teachers' rooms, hear the
phone call and unlatch the north-hall doors. The storage room has the Rubber
Ball. On the roof Harry can inspect the drains, use the ball and turn the
valve. After the key washes down, Harry can return to the courtyard and
take the classroom key. Its door and onward route are still pending.

Checkpoint saves restore the infirmary pose, pickups and story flags.
The diagnostic room inspector on `diagnostics/dsi` starts a fresh
session and can load all 34 connected rooms using the normal room loader.
It keeps its own notebook files.

## Latest verification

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
- Two BlocksDS builds reproduced the TWL ROM and all 42 local data files.
  Only `otherworld.dat` changes from the valve build. It includes the
  key, pickup animation and a 64 × 128 gutter atlas. The updated
  1,181,348-byte file leaves the earlier courtyard collision data intact.

## Build and media

- BlocksDS 1.24.0 and Wonderful GCC 16.2.0 build a TWL-only ROM (unit
  code 3) with native 256 × 192 top-screen output. The production lower
  LCD stays black.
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

| Scene | PS1 mean interval | DSi emulator mean interval |
| --- | ---: | ---: |
| Piano keyboard | 16.68 ms | 16.715 ms |
| Silver medallion prompt | 33.37 ms | 33.374 ms |
| Upstairs north hall | 34.22 ms | 33.374 ms |
| Roof walking | 35.748 ms | 33.368 ms |
| Valve water, unplugged | 33.47 ms | 33.34 ms |
| Valve water, plugged | 50.05 ms | 33.36 ms |
| Classroom key prompt and pickup | 50.05 ms during the prompt (110 intervals) | 33.43 ms over the pickup scene (180 intervals) |

The earlier measurements include camera, collision, poster, alpha and
lighting comparisons, with reproduction notes in the diagnostics worktree.
[Measurement history through the valve](https://github.com/Sanrax/sh1dsi/blob/f5c04815ab68bafa6b084b63f9bffa5f456035d7/docs/PORT_STATUS.md)

## Remaining work

The full game is incomplete. The port starts at the school and still needs the
opening, linked campaign progression, enemies and combat, remaining cutscenes
and audio, and save points beyond the infirmary. School lighting and collision
have targeted PS1 comparisons. Whole-map coverage and hardware pacing remain
unverified.

1. Connect the second-floor corridor and key door. The PS1 replay captured
   the unlock notice and the arrival at MAP1_S03 point 52.
2. Port the classroom and its continuation toward the library, checking room collision and decals along the way.
3. Measure boot, frame pacing and checkpoint I/O on physical console SD and DSpico.

Based on the original GPL-3.0 decompilation, Copyright (C) 2026
shdecompilations. [Pinned upstream source](https://github.com/shdecompilations/silent-hill-decomp/tree/ecbb0d8e3881cf2f0cb9fa700f3bb1a74b6d34ce)
