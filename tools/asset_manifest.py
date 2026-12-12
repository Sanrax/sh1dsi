"""Validate the local DSi asset package before copying it to an SD card."""

import argparse
import re
import struct
import zlib
from pathlib import Path

NAME = "manifest.dat"
# Increment when the package gains a required asset or changes a file schema.
VERSION = 11
HEADER = struct.Struct("<4sHH")
ENTRY = struct.Struct("<32sI4sI")
MAX_ASSETS = 256


def valid_name(name):
    return re.fullmatch(rb"[a-z0-9]{1,27}\.dat", name) and name != NAME.encode("ascii")


def manifest_bytes(assets):
    if not 1 <= len(assets) <= MAX_ASSETS:
        raise ValueError("invalid asset count")
    manifest = bytearray(HEADER.pack(b"SHMF", VERSION, len(assets)))
    for filename, data in sorted(assets.items()):
        name = filename.encode("ascii")
        if not valid_name(name) or not 4 <= len(data) < 1 << 32:
            raise ValueError(f"invalid asset {filename}")
        manifest.extend(ENTRY.pack(name, len(data), data[:4], zlib.crc32(data)))
    return manifest


def verify(directory):
    manifest = (directory / NAME).read_bytes()
    if len(manifest) < HEADER.size:
        raise ValueError("asset manifest is incomplete")
    magic, version, count = HEADER.unpack_from(manifest)
    if (magic, version) != (b"SHMF", VERSION):
        raise ValueError("unsupported asset manifest")
    if not 1 <= count <= MAX_ASSETS or len(manifest) != HEADER.size+count*ENTRY.size:
        raise ValueError("invalid asset manifest size")
    previous = b""
    for name, length, prefix, crc in ENTRY.iter_unpack(manifest[HEADER.size:]):
        name = name.rstrip(b"\0")
        if not valid_name(name) or name <= previous or length < 4:
            raise ValueError("invalid manifest entry")
        path = directory / name.decode("ascii")
        if path.stat().st_size != length:
            raise ValueError(f"incorrect size for {path.name}")
        with path.open("rb") as asset:
            head = asset.read(4)
            checksum = zlib.crc32(head)
            while chunk := asset.read(65536):
                checksum = zlib.crc32(chunk, checksum)
        if head != prefix or checksum != crc:
            raise ValueError(f"incorrect contents for {path.name}")
        previous = name
    return count


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    try:
        count = verify(parser.parse_args().directory)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}. Run tools/prepare_assets.py with your CUE.\n")
    print(f"Verified {count} local assets")
