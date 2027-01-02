"""Validate the local DSi asset package before copying it to an SD card."""

import argparse
import re
import struct
import zlib
from pathlib import Path

NAME = "manifest.dat"
# Increment when the package gains a required asset or changes a file schema.
VERSION = 100
HEADER = struct.Struct("<4sHH")
ENTRY = struct.Struct("<32sI4sI")

# File formats and basenames required by the runtime. The four untagged door
# notices start with glyph counts. The boot check still compares their prefixes.
FORMATS = {
    "----": "eastdoor gordondoor librarylock westlatch",
    "SHA4": "alley",
    "SHB3": "splithead",
    "SHBL": "blood",
    "SHBT": "boot",
    "SHCB": "churchbell",
    "SHCF": "cybil",
    "SHCH": "cheryl",
    "SHC2": "churchitems",
    "SHCR": "camera",
    "SHCW": "cafewindow",
    "SHD2": "roofdrain",
    "SHDC": "dahlia",
    "SHDL": (
        "alleyfence alleyobject alleyremains boilerreturn cafeexit cheryltext corpse courtyardintro "
        "cybiltext dahliavoices deadend dream footsteps matchtext openingtext radioalert "
        "redirect schoolnote sketchbook dogclue levindoor locktext eclipse keymaptext streetblock stretcher wheelchair wreck"
    ),
    "SHDP": "bridgepanel",
    "SHEF": "alleyenemies bird schoolgrey uppergrey othergrey altuppergrey creeper uppercreeper",
    "SHEG": "groaner townbird",
    "SHF4": "handgun hprgun rifle shotgun",
    "SHF2": "fxboiler fxcafe fxcommon fxlocks fxkeys fxmedals fxopening fxroof fxslot",
    "SHFX": "particles",
    "SHGO": "gameover",
    "SHI2": "inventory",
    "SHBG": "toschool sketchart stkennel inkennel keymap lockviews",
    "SHIE": "interactions",
    "SHJ3": "jammeddoors",
    "SHLI": "locker",
    "SHM2": "music",
    "SHR8": (
        "basement boiler classroomnorth classroomsouth clockroom corridor courtyard east "
        "eastclassroomnorth eastclassroomsouth fartower library libraryreserve "
        "otherworldbasement otherworldeast otherworldentrance otherworldinfirmary "
        "otherworldlobby otherworldnorth otherworldside otherworldsouth otherworlduppereast "
        "otherworlduppermens otherworlduppernorth otherworlduppersouth otherworldupperwest "
        "otherworldwest passage reception restroom roofstairs schooleastclassnorth "
        "schooleastclasssouth schoollibrary schoollobby schoollocker schoolmensroom schoolrear "
        "schoolreception schoolreserve schoolrestroom schoolwest south splitheadarena "
        "storageroom teachersnorth teacherssouth uppermensroom uppernortheast uppernorthwest "
        "upperrestroom uppersoutheast uppersouthwest upperwest westclassroomnorth "
        "westclassroomsouth firstfloor uppernorth infirmary laboratory rooftop otherworld "
        "otherworldlocker basementstorage mensrestroom otherworldboiler restoredboiler equipment room north"
    ),
    "SHM7": "movement",
    "SHMU": "song11 song18 song26 song27 song3 song30 song6 song8 song9",
    "SHN1": "notebook",
    "SHN3": "cafenotices townnotices schoolentry levinnotices yardnotices",
    "SHTG": "townreach",
    "SHO6": "opening",
    "SHP1": "pianotext player",
    "SHP2": "csaw drill",
    "SHP3": "papermap",
    "SHPH": "phone",
    "SHP5": "alleyitems cafeitems levinitems yarddrinks streetkeys yardkey",
    "SHPL": "piano",
    "SHR1": "cardslot",
    "SHRA": "radio",
    "SHRS": "shotgunstall",
    "SHS1": "score",
    "SHS2": (
        "alleyend alleyentry ambush balkanchurch bridgecontrol cafe gordonhouse gordonyard "
        "nightmare openingstreet schoolstreet nightstreet sketchalley levinhouse dogyard levinyard"
    ),
    "SHT2": "tower",
    "SHTD": "teacherdirectory",
    "SHTR": "transitions",
    "SHUI": "options title",
    "SHV1": "hand",
    "SHV2": "roofvalve",
    "SHW3": "axe hammer katana knife pipe",
    "SHWE": "environment",
    "SMV3": "alessa cafefilm churchfilm introfilm openingfilm sighting",
}
REQUIRED = {name + ".dat": tag.encode("ascii") for tag, names in FORMATS.items() for name in names.split()}


def write_header(path):
    # The device streams the manifest in canonical order, without allocating a second copy.
    lines = [f"enum {{ ManifestVersion = {VERSION} }};", "static const char *const requiredAssets[] = {"]
    if len(REQUIRED) != sum(len(names.split()) for names in FORMATS.values()):
        raise ValueError("duplicate required asset")
    for name, tag in sorted(REQUIRED.items()):
        if not valid_name(name.encode("ascii")) or len(tag) != 4:
            raise ValueError(f"invalid contract entry {name}")
        lines.append(f'    "{tag.decode("ascii")}{name}",')
    path.write_text("\n".join(lines + ["};", ""]), encoding="ascii")


def check_format(name, prefix):
    tag = REQUIRED[name]
    if tag != b"----" and prefix != tag:
        raise ValueError(f"incorrect format for {name}")


def valid_name(name):
    return re.fullmatch(rb"[a-z0-9]{1,27}\.dat", name) and name != NAME.encode("ascii")


def manifest_bytes(assets):
    if assets.keys() != REQUIRED.keys():
        difference = sorted(assets.keys() ^ REQUIRED.keys())
        raise ValueError(f"asset list differs from runtime contract: {difference}")
    manifest = bytearray(HEADER.pack(b"SHMF", VERSION, len(assets)))
    for filename, data in sorted(assets.items()):
        name = filename.encode("ascii")
        if not valid_name(name) or not 4 <= len(data) < 1 << 32:
            raise ValueError(f"invalid asset {filename}")
        check_format(filename, data[:4])
        manifest.extend(ENTRY.pack(name, len(data), data[:4], zlib.crc32(data)))
    return manifest


def verify(directory):
    manifest = (directory / NAME).read_bytes()
    if len(manifest) < HEADER.size:
        raise ValueError("asset manifest is incomplete")
    magic, version, count = HEADER.unpack_from(manifest)
    if (magic, version) != (b"SHMF", VERSION):
        raise ValueError("unsupported asset manifest")
    if count != len(REQUIRED) or len(manifest) != HEADER.size+count*ENTRY.size:
        raise ValueError("invalid asset manifest size")
    entries = ENTRY.iter_unpack(manifest[HEADER.size:])
    for expected, (name, length, prefix, crc) in zip(sorted(REQUIRED), entries, strict=True):
        if name.rstrip(b"\0") != expected.encode("ascii") or length < 4:
            raise ValueError(f"expected manifest entry for {expected}")
        check_format(expected, prefix)
        path = directory / expected
        if path.stat().st_size != length:
            raise ValueError(f"incorrect size for {path.name}")
        with path.open("rb") as asset:
            head = asset.read(4)
            checksum = zlib.crc32(head)
            while chunk := asset.read(65536):
                checksum = zlib.crc32(chunk, checksum)
        if head != prefix or checksum != crc:
            raise ValueError(f"incorrect contents for {path.name}")
    return count


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--header", action="store_true", help="write the boot contract to PATH")
    parser.add_argument("path", type=Path)
    args = parser.parse_args()
    if args.header:
        write_header(args.path)
        parser.exit()
    try:
        count = verify(args.path)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}. Run tools/prepare_assets.py with your CUE.\n")
    print(f"Verified {count} local assets")
