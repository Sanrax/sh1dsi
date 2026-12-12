# Port status

## Playable route

- The production build starts at the Midwich piano and reaches Orridge Bridge. It covers both medallions, the boiler and tower, the Otherworld school puzzles, Split Head, restored Midwich, Gordon's house, Balkan Church and the drawbridge.
- Version 5 notebooks store player state, item quantities, equipped weapon, both magazines, story progression and enemy masks. The bottom screen supports item use, examination, equipment and reloading.
- The DSi renders at 256 × 192. Existing rooms use the shared PS1 camera road evaluator. The engine has shared combat, enemy slots, event dispatch and a sector loader.
- Generate assets locally from the verified USA 1.1 disc. The current package uses manifest version 13. Regenerate after updating from version 12.

## Engine work

- Room descriptors select flat, indexed or streaming assets. The sector reader owns its file and buffers. Camera storage covers eight packaged overlays with a separate USA 1.1 ID lookup.
- The production build verified 89 assets and booted to the piano in melonDS 1.1 DSi mode. Host checks covered all 21 outdoor sectors and four indexed interiors. The room inspector crossed from sector 0 to 1 in DSi mode.
- Enemy slots support optional grab callbacks, distance unloading, animated body separation and the nearest three radio candidates. Courtyard movement passed a short DSi check. Mixed real species and PS1 collision parity remain open.
- Field events handle contextual item use, arrival features and 22 original interaction points. The room inspector verified key use and lowering the drawbridge. Shared dynamic prop transforms remain open.
- Engine acceptance remains open. No new frame pacing or physical hardware measurements.

## Next work

1. Scope PCM banks to the rooms that need them.
2. Connect the radio query to the original interference loops and inventory toggle.
3. Attach environment and audio settings to the room catalog.

Campaign expansion remains on hold at Orridge Bridge. See the [engine checklist](sh1dsi_engine_completion_plan.md) and [verification archive](VERIFICATION_ARCHIVE.md).
