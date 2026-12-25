![Silent Hill Nintendo DSi Port banner](assets/sh1dsi_banner.jpeg)

A native Nintendo DSi port of the original PlayStation game, in development.
New Game opens with the crash and a playable stretch of snowy Old Town. The chase and the route to school are still in development. A separate Midwich start reaches Orridge Bridge.
The game runs at 256 × 192 on the top screen, with keypad and touch controls for the lower-screen inventory.

## Install from a release

Choose the installer for your computer from [GitHub Releases](https://github.com/Sanrax/sh1dsi/releases) when a release is available. The downloads cover Windows x64, both Intel and Apple Silicon Macs, and Linux amd64 and arm64. Make the AppImage executable on Linux.

1. Select the CUE from your own **USA 1.1** PlayStation disc dump. Keep its raw BIN beside it.
2. Choose the root of your SD card or a dedicated staging folder with at least 250 MB free. On macOS, the installer removes AppleDouble metadata files throughout that destination after confirmation.
3. Click **Install**. The installer converts the disc locally and downloads the matching ROM and checksum from GitHub. Existing notebook saves are preserved.
4. Wait for verification. If you used a staging folder, copy `sh1dsi.nds` and `sh1dsi/` to the card root. Safely eject the card.

## Build and install from source

- [BlocksDS](https://blocksds.skylyrac.net/) and the Wonderful Toolchain with GNU Make. The build is verified with BlocksDS 2.1.0 and Wonderful GCC 16.2.0.
- Python 3.11 or newer, FFmpeg on your PATH, and the LZ4 shared library.
- Your own **USA 1.1** PlayStation disc dump in BIN/CUE format. Keep the BIN referenced by the CUE beside it.

From the repository root, generate the game data and build the SD-card package.

```sh
python3 tools/prepare_assets.py "/path/to/Silent Hill (USA).cue"
make -j4 sdcard
```

Copy `dist/sh1dsi.nds` and the `dist/sh1dsi/` folder to the root of your SD card.
The game currently supports only TWL (DSi) mode. NDS mode is currently not supported.

Keep converted game data and the original disc files private. Release packages exclude both.

## Controls

| Input | Action |
| --- | --- |
| D-pad | Walk or turn |
| B + Up or Down | Run forward or jump backward while the weapon is lowered |
| L, L + Left/Right, L + Down | Look ahead, sidestep, quick turn |
| A / B | Interact or confirm / cancel |
| Hold R + press A | Ready the equipped weapon and attack. For melee, tap A, hold A or press again during a tap for a follow-up. |
| Tap or hold A near a downed enemy | Face the enemy and tap A to kick or hold A to stomp. Lower a readied firearm first. |
| X / Y | Open the map / toggle the flashlight |
| START or tap **Inventory** | Pause play and open Status, including during combat. START resumes play. |
| Status | Left or Right selects an item. Up or Down chooses a command. A confirms, Y examines and B goes back. X opens the map. |
| Map | Press A or tap Zoom, then drag or use the D-pad to pan. L and R change floors. Y opens Status. B goes back. |
| START or Live on the map | Resume play with the current floor on the touch screen. Tap Live Off to dismiss it or Map to pause and browse. |
| SELECT in Status | Open Options. L or R switches to Extra Options. Choose Return to Title to leave the game after confirmation. |

The table shows Type 1 controls. Type 2 swaps L and R. Type 3 swaps X and SELECT, including Map and Options in Status. Weapon Control set to Switch lets you tap the ready button to raise or lower the weapon. Lower it and face the target before using a puzzle item.

Press A or tap during the warning or logos to go straight to the title. Any button or a tap skips the intro movie. Auto Load resumes your latest notebook after the logos unless you skip to the title.

Use notebooks to save. Tap a title menu entry or use the D-pad and A. Choose NEW GAME and a difficulty for the opening. START skips the crash or the awakening. Hold L while confirming difficulty to jump to the Midwich piano. The lower left shows the build commit. CONTINUE uses your most recent valid notebook. LOAD opens the slot list.

## Development

The optional [installer checklist](docs/sh1dsi-installer-spec.md) covers packaging and verification. To run the GUI offline after building the ROM, use Python with Tk and the dedicated installer environment. The normal build above needs no installer packages.

```sh
python3 -m venv .venv-installer
.venv-installer/bin/pip install -r installer/requirements.txt
.venv-installer/bin/python -m installer.app --rom sh1dsi.nds
```

The **Release** workflow runs a build-only check on manual dispatch. To publish, write your changelog and publish a GitHub release with any tag. The workflow attaches the five installers, `sh1dsi.nds` and `SHA256SUMS.txt`, then adds a Downloads table to the release notes. Tagged installers fetch the corresponding release by default. Use `--rom` with a manual build.

See the [port status](docs/PORT_STATUS.md) and [Act 1 plan](docs/sh1dsi-act1-completion-plan.md).
The port uses the [Silent Hill decompilation](https://github.com/shdecompilations/silent-hill-decomp) as its gameplay reference.
See [LICENSE](LICENSE) for licensing.
