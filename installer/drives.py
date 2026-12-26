"""Discover mounted removable media without mounting or modifying any volume."""
import ctypes
import json
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys

from installer import system_env


def windows():
    kernel = ctypes.windll.kernel32
    mask = kernel.GetLogicalDrives()
    for index in range(26):
        root = f"{chr(65 + index)}:\\"
        if (not mask & (1 << index) or root[:2] in {"C:", os.getenv("SystemDrive", "").upper()}
                or kernel.GetDriveTypeW(root) != 2):
            continue
        label = ctypes.create_unicode_buffer(261)
        if kernel.GetVolumeInformationW(root, label, len(label), None, None, None, None, 0):
            yield Path(root), label.value


def macos():
    data = subprocess.check_output(["diskutil", "list", "-plist", "external", "physical"],
                                   stderr=subprocess.DEVNULL, timeout=5)
    for disk in plistlib.loads(data)["AllDisksAndPartitions"]:
        for volume in [disk, *disk.get("Partitions", [])]:
            mount = Path(volume.get("MountPoint") or "")
            if mount.parent == Path("/Volumes") and not mount.is_symlink() and mount.is_mount():
                yield mount, volume.get("VolumeName")


def linux():
    data = subprocess.check_output(
        ["lsblk", "-J", "-o", "NAME,RM,HOTPLUG,MOUNTPOINT,LABEL,SIZE,TRAN"],
        stderr=subprocess.DEVNULL, timeout=5, env=system_env())

    def partitions(device, removable=False):
        removable = (removable or device.get("rm") in (True, "1", "true")
                     or device.get("tran") in ("usb", "mmc"))
        mount = device.get("mountpoint")
        if removable and mount and mount.startswith("/"):
            path = Path(mount)
            if (path not in (Path("/"), Path("/home"))
                    and not any(path.is_relative_to(root) for root in
                                ("/boot", "/efi", "/System", "/usr", "/var", "/etc"))):
                yield path, device.get("label")
        for child in device.get("children", []):
            yield from partitions(child, removable)

    for device in json.loads(data)["blockdevices"]:
        yield from partitions(device)


def removable():
    discover = {"win32": windows, "darwin": macos}.get(sys.platform, linux)
    choices = {}
    try:
        for path, label in discover():
            try:
                free = shutil.disk_usage(path).free
            except OSError:
                continue
            choices[f"{label or 'Removable drive'} ({path}) — {free/1e9:.1f} GB free"] = path
    except (OSError, ValueError, KeyError, subprocess.SubprocessError, plistlib.InvalidFileException):
        pass  # Manual selection remains available without platform tools.
    return choices
