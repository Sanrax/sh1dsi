# SH1DSi — Standalone Cross-Platform GUI Installer Spec

**Baseline:** `master` (`2dd3256`) **Goal:** Ship a zero-dependency, NSIS-style GUI installer for Windows (`x64`), macOS (`arm64` & `x86_64`), and Linux (`amd64` & `arm64` AppImages) that respects OS light/dark mode, bundles a minimal LGPL FFmpeg + `lz4` + `tools/*.py`, converts the user's `Silent Hill (USA).cue` into `<drive>/sh1dsi/`, fetches the matching `sh1dsi.nds` from GitHub Releases (SHA-256 verified), and writes both to a user-selected removable drive.

## 1. Preserve Existing Local Dev & `Makefile` Workflow (`tools/`, `Makefile`)

**Hard constraints:**

* Do **not** alter or break the existing local developer/testing workflow. `Makefile`, `make`, `make sdcard`, `python3 tools/prepare_assets.py <cue>`, and `python3 tools/asset_manifest.py dist/sh1dsi` must continue to work identically with system `python3` without requiring the installer or any new Python packages (`sv-ttk`, `lz4`, `pyinstaller`).

* **Local installer venv:** Use `.venv-installer/bin/python` (and `.venv-installer/bin/pip`) at the repo root for running, testing, and packaging `installer/`. Add `.venv-installer/` to `.gitignore` and never install installer dependencies into system Python.

* **`tools/prepare_assets.py`**:

  * Add optional `output_dir=OUTPUT` and `progress=None` parameters to `prepare(cue, output_dir=OUTPUT, progress=None)` (plus an optional `--output` CLI flag defaulting to `dist/sh1dsi`).
  * Report step progress via `progress(step_index, total_steps, label)` only when provided, and replace the hardcoded `"dist/sh1dsi/"` log string with `output_dir`.

* **`tools/movie.py`**:

  * Keep existing system `ffmpeg` + `ctypes.util.find_library("lz4")` behavior as the default fallback for local dev.
  * Resolve `ffmpeg` in order: `os.environ.get("SH1DSI_FFMPEG")` → bundled binary under `Path(sys._MEIPASS) / "bin" / ("ffmpeg.exe" if os.name == "nt" else "ffmpeg")` (when frozen) → `shutil.which("ffmpeg")`.
  * Resolve LZ4 compression in order: optional `lz4.block.compress(data, store_size=False)` (if Python `lz4` wheel is bundled) → `os.environ.get("SH1DSI_LZ4")` / bundled `liblz4` → `ctypes.util.find_library("lz4")`.
  * On Windows, pass `creationflags=subprocess.CREATE_NO_WINDOW` to `subprocess.run` / `check_output` so no console window flashes during movie conversion.

* **Post-write verification**: Reuse `tools/asset_manifest.py:verify(target_sh1dsi_dir)` after conversion to verify every `.dat` file's size, magic prefix, and CRC32 on the target drive.

## 2. Installer Package (`installer/`)

### Layout

* `installer/app.py` — `tkinter`/`ttk` NSIS-style 5-step wizard & background worker thread.
* `installer/theme.py` — OS light/dark detection + `sv-ttk` / `ttk.Style` theming + Windows DPI & dark title bar.
* `installer/drives.py` — Safe per-OS removable drive enumeration (zero third-party deps).
* `installer/release.py` — Pinned GitHub Release `sh1dsi.nds` + `SHA256SUMS.txt` download & SHA-256 verification.
* `installer/build_meta.py` — Generated/populated at CI build time (`RELEASE_TAG`, `BUILD_ID`, `MANIFEST_VERSION`, `FFMPEG_VERSION`, `FFMPEG_SOURCE_URL`, `FFMPEG_CONFIGURE_FLAGS`).
* `assets/installer_sidebar.png` (user-provided welcome sidebar image) & `assets/launcher-icon.png` (window/header/AppImage icon) — both PNG, loaded natively via `tk.PhotoImage` (no Pillow required), bundled alongside license texts (`LICENSE`, `COPYING.LGPLv2.1`, `LZ4_LICENSE`).

### OS Light/Dark Mode & NSIS Styling (`installer/theme.py`)

* **System theme detection (stdlib only)**:
  * **Windows:** Read `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\AppsUseLightTheme` via `winreg` (`0` = dark, `1` = light).
  * **macOS:** Run `defaults read -g AppleInterfaceStyle` (`"Dark"` = dark, non-zero exit = light).
  * **Linux:** Query `org.freedesktop.portal.Desktop` (`org.freedesktop.appearance` `color-scheme`: `1` = dark) via `gdbus`, falling back to `gsettings get org.gnome.desktop.interface color-scheme` / `GTK_THEME` containing `dark`.
* **Applying the theme**:
  * Use **`sv-ttk`** (`sv_ttk.set_theme("dark" if is_dark else "light")`) on top of `ttk` so Windows, macOS, and Linux all render crisp native-feeling light and dark widgets.
  * On Windows: call `ctypes.windll.shcore.SetProcessDpiAwareness(1)` before creating `tk.Tk()`, and when dark mode is active set `DwmSetWindowAttribute` (`DWMWA_USE_IMMERSIVE_DARK_MODE = 20`) on the window HWND so the title bar matches.
  * Define a small palette dict (`header_bg`, `sidebar_bg`, `text_bg`, `text_fg`, `muted_fg`) for non-`ttk` widgets (`tk.Text` license/log boxes, header strip, sidebar) so nothing stays stuck on white in dark mode.

### 5-Step NSIS-Style Wizard (`installer/app.py`)

The fixed 580×420 window has a 580×360 content area. The bottom 60 pixels contain a `ttk.Separator` and persistent navigation controls (`< Back`, `Next >` / `Install`, `Cancel`). Dimensions scale with DPI.

1. **Welcome:** 164×360 left sidebar displaying the user-provided `assets/installer_sidebar.png` via native `tk.PhotoImage` + right-hand title, short description of what will be written (`sh1dsi/` + `sh1dsi.nds`), and `SH1DSi Build <seven-character commit hash>`.
2. **Third-Party Licenses & Notices:** Informational screen (normal `Next >` button—**not** an "I Agree" EULA gate). Header bar + scrollable read-only `tk.Text` (with tab/selector or combined view) displaying:
   * `sh1dsi` (`GPL-3.0-only`)
   * `FFmpeg` (`COPYING.LGPLv2.1` full text, pinned `FFMPEG_SOURCE_URL` pointing to `ffmpeg.org/releases/ffmpeg-<ver>.tar.xz`, and the exact `FFMPEG_CONFIGURE_FLAGS` used in CI)
   * `lz4` (`BSD-2-Clause` license text)
3. **Select Source & Destination:**
   * **PS1 Disc Image (`.cue`):** Read-only entry + **Browse...** button. Validate that the `.cue` exists, is readable, and its referenced `.bin` track(s) exist on disk before enabling `Install`.
   * **Target Removable Drive:** `ttk.Combobox` listing detected removable drives (`Label (Mount) — X.X GB free`) + **Refresh** button + fallback **Choose Folder...** button (for card readers that report as fixed disks or local staging).
   * **Pre-flight checks:** Warn if free space is below required margin (\~250 MB) or if `<target>/sh1dsi/` or `<target>/sh1dsi.nds` already exists (confirm overwrite before proceeding).
4. **Installing:**
   * Run work on a background `threading.Thread`, pushing `(percent, status_text, log_line)` messages to a `queue.Queue` polled via `root.after(50, ...)`.
   * Stage 1 (0–80%): Run `prepare_assets.prepare` in a temporary directory on the target. Verify staged data and recheck `asset_manifest.verify(target / "sh1dsi")` after replacing assets. Keep saves and roll back replacements on failure.
   * Stage 2 (80–95%): Download `sh1dsi.nds` + `SHA256SUMS.txt` from the matching GitHub Release tag (or copy local `--rom` if passed for dev testing), verify SHA-256, and atomically write `<target>/sh1dsi.nds`.
   * Stage 3 (95–100%, **macOS only**): Run `dot_clean -m <target>` (`subprocess.run(["dot_clean", "-m", str(target)], check=False)`) to strip AppleDouble `._*` metadata files from the target SD card so flashcart kernels do not list `._sh1dsi.nds` or `._*.dat` clutter (log any stderr warning without failing if run on a non-FAT folder).
   * Handle cancellation and errors cleanly without leaving corrupt `sh1dsi.nds` or partial temp files; show clear error details in the log box.
5. **Finish:** Confirm `<target>/sh1dsi/` and `<target>/sh1dsi.nds` are verified and ready (noting macOS dotfiles were cleaned on macOS), and remind the user to safely eject the SD card.

### Safe Removable Drive Detection (`installer/drives.py`)

Never list system/boot volumes (`/`, `C:\`, `/System`, `/boot`):

* **Windows:** `ctypes` `kernel32.GetLogicalDrives()` → `GetDriveTypeW() == 2` (`DRIVE_REMOVABLE`) → `GetVolumeInformationW()` for label + `shutil.disk_usage()`.
* **macOS:** `diskutil list -plist external physical` parsed with stdlib `plistlib`, resolving mounted partitions under `/Volumes/*` + `shutil.disk_usage()`.
* **Linux:** `lsblk -J -o NAME,RM,HOTPLUG,MOUNTPOINT,LABEL,SIZE,TRAN`, keeping mounted partitions where `rm` is truthy or `tran` is `"usb"` / `"mmc"` (and mountpoint is not `/`, `/boot`, `/home`).

### Matching ROM Download (`installer/release.py`)

* Fetch `https://github.com/Sanrax/sh1dsi/releases/download/{RELEASE_TAG}/SHA256SUMS.txt` and `sh1dsi.nds` using stdlib `urllib.request` with an explicit `User-Agent` and timeout.
* Verify the downloaded `sh1dsi.nds` SHA-256 matches `SHA256SUMS.txt` before moving it into `<target>/sh1dsi.nds`.
* Support an optional `--rom <path>` CLI flag on `installer/app.py` for offline/local testing before a tag is published.

## 3. Minimal LGPL FFmpeg & GitHub Actions Release Workflow (`.github/workflows/release.yml`)

Trigger on `release.published` for any tag and `workflow_dispatch`. Only published releases receive uploads. Manual builds use `--rom`. Both Mac builds use macOS 26 runners and target macOS 11 after [macOS 14 retirement](https://blog.github.com/changelog/2026-10-01-github-actions-macos-14-runner-image-retirement/).
The companion `retry.yml` retries failed Release runs only when every unsuccessful, non-skipped job failed to acquire a hosted runner. It stops after four total attempts, including manual reruns. Successful jobs are retained.

### Target Matrix

| Platform | Runner | Output Artifact |
| :--- | :--- | :--- |
| Windows x64 | `windows-latest` | `sh1dsi-installer-windows-x64.exe` |
| macOS Apple Silicon | `macos-26` | `sh1dsi-installer-macos-arm64.dmg` |
| macOS Intel | `macos-26-intel` | `sh1dsi-installer-macos-x86_64.dmg` |
| Linux amd64 | `ubuntu-22.04` | `sh1dsi-installer-linux-amd64.AppImage` |
| Linux arm64 | `ubuntu-22.04-arm` | `sh1dsi-installer-linux-arm64.AppImage` |

### Job 1: `build-nds` (`ubuntu-latest`)

* Build `sh1dsi.nds` in the `skylyrac/blocksds:slim-latest` job container. Stamp the first seven characters of `GITHUB_SHA` and verify the title string before checksumming the ROM.
* Generate `SHA256SUMS.txt` (`sha256sum sh1dsi.nds > SHA256SUMS.txt`).
* Upload `sh1dsi.nds` and `SHA256SUMS.txt` as workflow artifacts.

### Job 2: `build-ffmpeg` (5-target matrix above)

* Pin `FFMPEG_VERSION` to `9.1` and verify the downloaded `https://ffmpeg.org/releases/ffmpeg-${FFMPEG_VERSION}.tar.xz` against a hardcoded `FFMPEG_SHA256`.
* Cache the compiled binary + `COPYING.LGPLv2.1` via `actions/cache` keyed on `(target_id, FFMPEG_VERSION, flags-hash)`.
* Configure with minimal LGPL flags (note: the `psxstr` demuxer's configure name is **`str`**):

  ```bash
  ./configure \
    --disable-everything --disable-autodetect \
    --disable-doc --disable-ffplay --disable-ffprobe --disable-network --disable-debug \
    --enable-static --disable-shared \
    --enable-protocol=file,pipe \
    --enable-demuxer=str \
    --enable-decoder=mdec,adpcm_xa \
    --enable-encoder=rawvideo,pcm_s16le \
    --enable-muxer=rawvideo,pcm_s16le \
    --enable-filter=scale,pad,crop,format,aresample,aformat,null,anull
  ```
* **Intel macOS:** On an FFmpeg cache miss, verify the NASM 3.02 source archive against its pinned SHA-256 and build the assembler in the runner's temporary directory. Include the NASM version in the Intel FFmpeg cache key.
* **Windows:** Build inside MSYS2 UCRT64 (`msys2/setup-msys2` with `mingw-w64-ucrt-x86_64-gcc`, `make`, `nasm`) with `--extra-ldflags="-static"` so `ffmpeg.exe` has zero external MinGW DLL dependencies.
* **License safety gate:** Run `./ffmpeg -version` and fail the job if output contains `--enable-gpl` or `--enable-nonfree`.
* Upload `ffmpeg` (or `ffmpeg.exe`) + `COPYING.LGPLv2.1` as per-target artifacts.

### Job 3: `build-installer` (5-target matrix above; `needs: [build-ffmpeg]`)

* Install pinned Python build deps: `pyinstaller`, `lz4`, `sv-ttk`.
* Generate `installer/build_meta.py` with `RELEASE_TAG=${{ github.ref_name }}`, `BUILD_ID` from the first seven characters of `GITHUB_SHA`, `FFMPEG_VERSION`, `FFMPEG_SOURCE_URL`, and `FFMPEG_CONFIGURE_FLAGS`.
* Bundle `tools/`, `assets/installer_sidebar.png`, `assets/launcher-icon.png`, `COPYING.LGPLv2.1`, `LICENSE`, `lz4` license text, and the target's minimal `ffmpeg` binary under `bin/`.
* **Packaging**:
  * **Windows (`x64`):** Generate a multi-size ICO from `assets/launcher-icon.png` with Tk and embed it in the EXE using PyInstaller `--onefile --windowed --name sh1dsi-installer-windows-x64 --icon launcher.ico`.
  * **macOS (`arm64` & `x86_64`):** PyInstaller `--onedir --windowed --name "SH1DSi Installer"` → wrap `.app` into `sh1dsi-installer-macos-<arch>.dmg` via `hdiutil create`.
  * **Linux (`amd64` & `arm64`):** PyInstaller `--onedir` → populate `AppDir` (`AppRun`, `.desktop`, icon) → pack `sh1dsi-installer-linux-amd64.AppImage` (via `appimagetool-x86_64.AppImage`) and `sh1dsi-installer-linux-arm64.AppImage` (via `appimagetool-aarch64.AppImage`).

### Job 4: `publish-release` (`needs: [build-nds, build-installer]`)

* Set `permissions: contents: write`.
* Attach `sh1dsi.nds`, `SHA256SUMS.txt`, and all five platform installers to the triggering release using `${{ github.ref_name }}`.
* Generate the Downloads table from that release's five installer URLs after upload. On reruns, replace only the marked table and preserve the surrounding notes.

## 4. Verification and acceptance

* [x] **Local workflow** — Unchanged Makefile. System Python 3.14.11, FFmpeg 9.1, liblz4, BlocksDS 2.1.0 and Wonderful GCC 16.2.0 passed conversion, manifest verification, `make`, `make sdcard` and `make -j4 sdcard` without installer packages.
* [x] **Converter parity** — Minimal FFmpeg 9.1 passed the license check and reproduced all six SMV3 files byte for byte. SHA-256 matched for all 182 assets and the manifest.
* [x] **Linux appearance** — Checked light and dark wizard screens, including the notices and log. The light check simulated the portal preference.
* [x] **Windows layout** — Windows CI rendered both themes at simulated 150% DPI and checked font size, window dimensions, log height and navigation visibility. A Linux fixture exercised the Windows dark title bar call. Its appearance on a physical Windows display remains unconfirmed.
* [x] **Local install** — Drove `.venv-installer/bin/python -m installer.app --rom sh1dsi.nds` and the frozen Linux build through Finish in test folders. Manifest verification and ROM SHA-256 passed. The release reader verified the CI ROM and checksum with simulated release URLs. Fixture checks covered checksum failure, rollback, cancellation and save preservation.
* [x] **macOS cleanup** — Both macOS runners used `ditto` to generate AppleDouble metadata. `dot_clean -m` left zero `._*` files and preserved both companion files in a test folder.
* [x] **CI dry run** — [Run 51829369437](https://github.com/Sanrax/sh1dsi/actions/runs/51829369437) at `4bd6afb` verified the ROM build ID, all five FFmpeg license gates and all five packaged launches with Python 3.14.11. The [earlier ROM check](https://github.com/Sanrax/sh1dsi/actions/runs/51826852481) matched `SHA256SUMS.txt`. Publishing was skipped. Test a live release download after the first tag.
