# Port status

## Playable route

- The production build starts at the Midwich piano and reaches Orridge Bridge. It covers both medallions, the boiler and tower, the Otherworld school puzzles, Split Head, restored Midwich, Gordon's house, Balkan Church and the drawbridge.
- Version 5 notebooks store player state, item quantities, equipped weapon, both magazines, story progression and enemy masks. The bottom screen supports item use, examination, equipment and reloading.
- The DSi renders at 256 × 192. Existing rooms use the shared PS1 camera road evaluator. The engine has shared combat, enemy slots, event dispatch and a sector loader.
- Generate assets locally from the verified USA 1.1 disc. The current package uses manifest version 12.

## Engine work

- Room descriptors select flat, indexed or streaming assets. The sector reader owns its file and buffers. Camera storage covers eight packaged overlays with a separate USA 1.1 ID lookup.
- The production build verified 89 assets and booted to the piano in melonDS 1.1 DSi mode. Host checks covered all 21 outdoor sectors and four indexed interiors. The streaming change still needs a live boundary crossing.
- Engine acceptance remains open. No new frame pacing or physical hardware measurements.

## Next work

1. Route item use and arrival features through field events.
2. Verify optional enemy callbacks and proximity queries for radio playback.
3. Attach environment and audio settings to the room catalog.

Campaign expansion remains on hold at Orridge Bridge. See the [engine checklist](sh1dsi_engine_completion_plan.md) and [verification archive](VERIFICATION_ARCHIVE.md).
