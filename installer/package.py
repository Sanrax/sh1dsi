"""Freeze from an explicit source list, separate from the local SD-card build."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

from installer import build_meta

ROOT = Path.cwd()
BUILD = ROOT / "build/installer"
OUTPUT = BUILD / "dist"


def windows_icon():
    """Pack integer-scaled copies of the launcher art into a PNG-based ICO."""
    import tkinter as tk

    root = tk.Tk()
    root.withdraw()
    try:
        art = tk.PhotoImage(master=root, file=str(ROOT / "assets/launcher-icon.png"))
        if (art.width(), art.height()) != (32, 32):
            raise ValueError("Expected a 32×32 launcher icon")
        images = [art.zoom(scale).data(format="png") for scale in (1, 2, 3, 4, 8)]
    finally:
        root.destroy()

    icon = BUILD / "launcher.ico"
    with icon.open("wb") as out:
        out.write(struct.pack("<HHH", 0, 1, len(images)))
        offset = 6 + 16 * len(images)
        for png in images:
            width, height = struct.unpack_from(">II", png, 16)
            # ICO uses a zero dimension to represent 256 pixels.
            out.write(struct.pack("<BBBBHHII", width & 255, height & 255, 0, 0,
                                  1, 32, len(png), offset))
            offset += len(png)
        out.writelines(images)
    return icon


def freeze(tag):
    ffmpeg = ROOT / "build/ffmpeg" / ("ffmpeg.exe" if os.name == "nt" else "ffmpeg")
    ffmpeg.chmod(0o755)
    version = subprocess.check_output([ffmpeg, "-version"], text=True)
    if (not version.startswith(f"ffmpeg version {build_meta.FFMPEG_VERSION} ")
            or "--enable-gpl" in version or "--enable-nonfree" in version):
        raise ValueError("Wrong FFmpeg build")
    config = version.split("configuration: ", 1)[1].splitlines()[0].replace("'", "").split()
    if config != build_meta.FFMPEG_CONFIGURE_FLAGS:
        raise ValueError(f"Unexpected FFmpeg configuration: {config}")

    # Generate metadata only in the packaging tree, never in the source checkout.
    package = BUILD / "installer"
    package.mkdir(parents=True, exist_ok=True)
    for name in ("__init__", "app", "drives", "install", "release", "theme"):
        shutil.copyfile(f"installer/{name}.py", package / f"{name}.py")
    fields = ("BUILD_ID", "MANIFEST_VERSION", "FFMPEG_VERSION", "FFMPEG_SOURCE_URL", "FFMPEG_CONFIGURE_FLAGS")
    meta = f"RELEASE_TAG = {tag!r}\n" + "".join(
        f"{key} = {getattr(build_meta, key)!r}\n" for key in fields)
    (package / "build_meta.py").write_text(meta, encoding="utf-8")

    data = ["LICENSE:.", "assets/installer_sidebar.png:assets", "assets/launcher-icon.png:assets",
            "source/school_cells.def:source", "source/item_catalog.def:source", "tools/*.py:tools",
            "installer/licenses/*LICENSE:installer/licenses",
            "build/ffmpeg/COPYING.LGPLv2.1:installer/licenses"]
    options = ["--onedir", "--name", "sh1dsi-installer"]
    if sys.platform == "win32":
        options = ["--onefile", "--windowed", "--name", "sh1dsi-installer-windows-x64",
                   "--icon", str(windows_icon())]
    elif sys.platform == "darwin":
        options = ["--onedir", "--windowed", "--name", "SH1DSi Installer"]
    # tools/*.py run directly from the bundle so their relative catalog paths
    # work just like the CLI. Include dependencies of those unanalysed scripts.
    subprocess.run([sys.executable, "-m", "PyInstaller", "--noconfirm", "--clean", *options,
                    "--paths", str(BUILD), "--collect-data", "sv_ttk",
                    "--hidden-import", "lz4.block", "--hidden-import", "array",
                    "--hidden-import", "ctypes.util", "--hidden-import", "zlib",
                    "--add-binary", f"{ffmpeg}:bin",
                    *(f"--add-data={ROOT / item}" for item in data), "installer/app.py"],
                   cwd=BUILD, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    args = parser.parse_args()
    freeze(args.tag)


if __name__ == "__main__":
    main()
