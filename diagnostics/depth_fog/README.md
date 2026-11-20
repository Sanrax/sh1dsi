# Native depth fog probe

Build with `make` and run `depth_fog.nds` in DSi mode. The top LCD shows
two rows of 12 white panels. Panels in the upper row use the W-buffer
fog table and darken with distance. The lower row stays white for
comparison. Press A to toggle fog. The bottom LCD stays black.

The panels use procedural geometry and a synthetic density table. Each
table entry is 1,024 units apart in Q12 eye-space depth. The first entry
lies one step after the fog offset.
[DS fog table and blending](https://mgba-emu.github.io/gbatek/#ds-3d-toon-edge-fog-alpha-blending-anti-aliasing)
