"""Source defaults. Release builds stamp these values before freezing."""
from pathlib import Path
import sys

from tools.asset_manifest import VERSION as MANIFEST_VERSION

RELEASE_TAG = None
FFMPEG_VERSION = "7.1.1"
FFMPEG_SOURCE_URL = f"https://ffmpeg.org/releases/ffmpeg-{FFMPEG_VERSION}.tar.xz"
FFMPEG_CONFIGURE_FLAGS = Path(__file__).with_name("ffmpeg.flags").read_text().split()
if sys.platform == "win32":
    FFMPEG_CONFIGURE_FLAGS.append("--extra-ldflags=-static")
