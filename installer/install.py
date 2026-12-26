"""Run conversion and verification off the Tk thread."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from installer import build_meta, release

ROOT = Path(__file__).resolve().parents[1]
# The converter scripts import each other as siblings and read ../source/*.def.
sys.path.insert(0, str(ROOT / "tools"))
import asset_manifest
import disc
import prepare_assets


class Cancelled(Exception):
    pass


def validate_cue(cue):
    if not cue.is_file() or cue.suffix.lower() != ".cue":
        raise ValueError("Select a readable .cue file.")
    track = disc.track_from_cue(cue)
    if track.suffix.lower() != ".bin" or not track.is_file():
        raise ValueError(f"Missing BIN track: {track}")
    with track.open("rb") as stream:
        if os.fstat(stream.fileno()).st_size != disc.TRACK_BYTES:
            raise ValueError("Wrong BIN size. Use a USA 1.1 raw disc image.")


def check_target(target):
    if not target.is_dir():
        raise ValueError("The destination is no longer available.")
    if target in (Path.home(), Path("/"), Path("/home"), Path("/Volumes"), Path("/System"),
                  Path("/boot"), Path("/usr"), Path("/etc"), Path("/var")):
        raise ValueError("Select the SD card or a dedicated installation folder.")
    if os.name == "nt" and target == Path(os.environ.get("SystemDrive", "C:") + "\\"):
        raise ValueError("Choose a destination outside the system drive root.")
    data, rom = target / "sh1dsi", target / release.ROM
    for path in (data, rom):
        if path.is_symlink() or getattr(path, "is_junction", lambda: False)():
            raise ValueError(f"Cannot install through a link: {path}")
    if (data.exists() and not data.is_dir()) or (rom.exists() and not rom.is_file()):
        raise ValueError("Unexpected file or directory at the installation path.")
    return data.exists() or rom.exists()


def commit(stage, target):
    """Preserve saves and unrelated files. Roll back replaced assets on failure."""
    data = target / "sh1dsi"
    backup = stage / "previous"
    backup.mkdir()
    replaced = []
    created = not data.exists()
    data.mkdir(exist_ok=True)
    try:
        for source in (stage / "sh1dsi").iterdir():
            dest = data / source.name
            if dest.is_symlink() or (dest.exists() and not dest.is_file()):
                raise ValueError(f"Unexpected asset path: {dest}")
            old = backup / source.name if dest.exists() else None
            if old:
                dest.replace(old)
            replaced.append((dest, old))
            source.replace(dest)
        count = asset_manifest.verify(data)
        (stage / release.ROM).replace(target / release.ROM)
    except Exception:
        for dest, old in reversed(replaced):
            if old:
                old.replace(dest)
            else:
                dest.unlink(missing_ok=True)
        if created:
            data.rmdir()
        raise
    return count


def clean_metadata(target, report):
    try:
        result = subprocess.run(["dot_clean", "-m", str(target)], check=False,
                                capture_output=True, text=True, errors="replace")
    except OSError as error:
        report(98, "Metadata cleanup unavailable", str(error))
        return False
    if result.stderr or result.returncode:
        report(98, "Metadata cleanup warning", result.stderr.strip() or f"dot_clean exited {result.returncode}")
        return False
    return True


def install(cue, target, local_rom, overwrite, cancelled, report):
    def check_cancel():
        if cancelled.is_set():
            raise Cancelled

    def progress(step, total, label):
        check_cancel()
        report(78 * step // total, label, label)

    validate_cue(cue)
    if asset_manifest.VERSION != build_meta.MANIFEST_VERSION:
        raise ValueError("The installer and converter manifest versions differ.")
    if not local_rom and not build_meta.RELEASE_TAG:
        raise ValueError("Start this source build with --rom sh1dsi.nds.")
    if local_rom and not local_rom.is_file():
        raise ValueError(f"Missing local ROM: {local_rom}")
    if check_target(target) and not overwrite:
        raise ValueError("Confirm replacement of the existing installation.")
    device = target.stat().st_dev
    # Stage on the card so verification checks the actual medium and renames
    # stay on one filesystem. Never replace a working install on cancellation.
    with tempfile.TemporaryDirectory(dir=target, prefix=".sh1dsi-") as tmp:
        stage = Path(tmp)
        prepare_assets.prepare(cue, output_dir=stage / "sh1dsi", progress=progress)
        report(79, "Verifying assets", "Checking file sizes, signatures and CRC32…")
        count = asset_manifest.verify(stage / "sh1dsi")
        check_cancel()
        label = "Copying local ROM" if local_rom else f"Downloading {build_meta.RELEASE_TAG}"
        report(80, label, f"Verified {count} assets. {label}…")
        digest = release.stage_rom(stage / release.ROM, local_rom, check_cancel)
        report(94, "Verifying installation", f"ROM SHA-256: {digest}")
        if target.stat().st_dev != device or (check_target(target) and not overwrite):
            raise ValueError("Destination changed during installation. Select it again.")
        check_cancel()
        commit(stage, target)
    if sys.platform == "darwin":
        report(95, "Cleaning macOS metadata", "Running dot_clean…")
        return clean_metadata(target, report)
    return None
