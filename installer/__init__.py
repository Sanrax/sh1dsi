"""Desktop installer for the sh1dsi SD-card package."""
import os
import sys


def system_env():
    """Keep PyInstaller's private libraries out of Linux system utilities."""
    env = os.environ.copy()
    if sys.platform.startswith("linux") and hasattr(sys, "_MEIPASS"):
        original = env.pop("LD_LIBRARY_PATH_ORIG", None)
        if original:
            env["LD_LIBRARY_PATH"] = original
        else:
            env.pop("LD_LIBRARY_PATH", None)
    return env
