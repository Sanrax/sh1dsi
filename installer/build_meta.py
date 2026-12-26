"""Source defaults. Release builds stamp these values before freezing."""
from pathlib import Path
import os
import subprocess
import sys

from tools.asset_manifest import VERSION as MANIFEST_VERSION

RELEASE_TAG = None
BUILD_ID = os.environ.get("GITHUB_SHA", "")[:7]
if not BUILD_ID:
    try:
        BUILD_ID = subprocess.check_output(
            ["git", "rev-parse", "HEAD"], cwd=Path(__file__).parent,
            stderr=subprocess.DEVNULL, text=True)[:7]
    except (OSError, subprocess.CalledProcessError):
        BUILD_ID = None

FFMPEG_VERSION = "9.1"
FFMPEG_SOURCE_URL = f"https://ffmpeg.org/releases/ffmpeg-{FFMPEG_VERSION}.tar.xz"
FFMPEG_CONFIGURE_FLAGS = Path(__file__).with_name("ffmpeg.flags").read_text().split()
if sys.platform == "win32":
    FFMPEG_CONFIGURE_FLAGS.append("--extra-ldflags=-static")
