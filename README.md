![Silent Hill Nintendo DSi Port banner](assets/sh1dsi_banner.jpeg)

SH1DSi is a native port of Silent Hill (1999) from the PS1 to DSi. The game engine is reimplemented from scratch using the [Silent Hill decompilation project](https://github.com/shdecompilations/silent-hill-decomp) for game behavior and code reference. It features a full screen native resolution renderer on the top screen, and status/inventory management using the bottom screen, with touch input.

The port is not complete. Since development started at the Midwich school piano room at first, this section of the game up until Orridge bridge is playable, but without enemies other than the boss and Grey Children in the courtyard. Since then, a proper boot sequence into the original start has been added, with the intro movies, Old Town, and nightmare sequence leading into the Cafe. Taking the Pocket Radio after the first fight lets you explore the streets outside. The route to Midwich is still in progress. Holding L while starting a new game will drop you into the piano room, while a regular new game will start at the original intro sequence.

## Installing from a release

Choose the installer for your computer from [GitHub Releases](https://github.com/Sanrax/sh1dsi/releases). Windows, Linux, and MacOS are supported, with ARM64 builds available for Linux and Mac.

1. Dump your Silent Hill 1.1 USA disc to bin/cue format and place it on your PC.
    - Other versions of the game are not supported.
1. Run the installer, and select the `.cue` file for your Silent Hill copy. The `.bin` should be in the same folder as your `.cue`.
1. Select your SD card to install the game to. You may alternatively have the game files prepared onto a folder on your PC if you wish to copy them yourself.
1. Click `Install`. The installer will convert and copy the files onto your target disk.
    - An internet connection is required to download the precompiled `sh1dsi.nds` main ROM from GitHub.

## Building and installing from source

### Requirements:
- [**BlocksDS 2.1.0**](https://blocksds.skylyrac.net/)
- [**Python 3.11+**](https://www.python.org/downloads/)
    - Download using a package manager on Linux.
- **FFmpeg:**
    - **Windows - MSYS2 or Winget:**
        - Winget: `winget install "FFmpeg (Essentials Build)"`
        - MSYS2: `pacman -S mingw-w64-ucrt-x86_64-ffmpeg`
    - **Linux - Package Manager:**
        - Debian/Ubuntu: `sudo apt install ffmpeg`
        - Arch Linux: `sudo pacman -S ffmpeg`
        - Fedora: `sudo dnf install ffmpeg-free`
- **LZ4 library - System or pip package:**
    - **Python LZ4: `pip install lz4`**
        - (Use this for Windows, but is also an option for Linux)
    - **System LZ4:**
        - Debian/Ubuntu: `sudo apt install liblz4-1`
        - Arch Linux: `sudo pacman -S lz4`
        - Fedora: `sudo dnf install lz4-libs`
- **Silent Hill 1.1 USA disc dump in bin/cue format.**

### Compiling

```sh
python3 tools/prepare_assets.py "/path/to/Silent Hill (USA).cue"
make -j4 sdcard
```

From the `dist` folder, copy `sh1dsi.nds` and the `sh1dsi` folder to the root of your SD card.

## Controls

| Input | Action |
| --- | --- |
| D-pad | Walk or turn |
| B + Up or Down | Run forward or jump backward while the weapon is lowered |
| L, L + Left/Right, L + Down | Look ahead, sidestep, quick turn |
| A / B | Interact or confirm / cancel |
| A or B during an untimed alley message | Reveal the rest of the line, then press again to dismiss it. |
| Hold R + press A | Ready the equipped weapon and attack. For melee, tap A, hold A or press again during a tap for a follow-up. |
| Tap or hold A near a downed enemy | Face the enemy and tap A to kick or hold A to stomp. Lower a readied firearm first. |
| X / Y | Open the map / toggle the flashlight |
| START or tap **Inventory** | Pause play and open Status, including during combat. START resumes play. |
| Status | Left or Right selects an item. Up or Down chooses a command. A confirms, Y examines and B goes back. X opens the map. |
| Map | Press A or tap Zoom, then drag or use the D-pad to pan. L and R change floors. Y opens Status. B goes back. |
| START or Live on the map | Resume play with the current floor on the touch screen. Tap Live Off to dismiss it or Map to pause and browse. |
| SELECT in Status | Open Options. L or R switches to Extra Options. Choose Return to Title to leave the game after confirmation. |

## Port Status and Info

See the [port status doc](docs/PORT_STATUS.md) and [Act 1 plan](docs/sh1dsi-act1-completion-plan.md) to track progress.
The port uses the [Silent Hill decompilation](https://github.com/shdecompilations/silent-hill-decomp) as its gameplay reference.
See [LICENSE](LICENSE) for licensing.
