"""Read the exact ROM for this installer and verify it on the destination."""
import hashlib
from pathlib import Path
import re
import ssl
import sys
from urllib.parse import quote
from urllib.request import Request, urlopen

from installer import build_meta

ROM = "sh1dsi.nds"
BASE = "https://github.com/Sanrax/sh1dsi/releases/download"


def download(name):
    if not build_meta.RELEASE_TAG:
        raise ValueError("This source build needs --rom pointing to a local sh1dsi.nds.")
    url = f"{BASE}/{quote(build_meta.RELEASE_TAG, safe='')}/{name}"
    request = Request(url, headers={"User-Agent": "sh1dsi-installer"})
    # A frozen OpenSSL can point at certificates on the build runner.
    if getattr(sys, "frozen", False) and sys.platform != "win32":
        for bundle in ("/etc/ssl/cert.pem", "/etc/ssl/certs/ca-certificates.crt",
                       "/etc/pki/tls/certs/ca-bundle.crt"):
            if Path(bundle).is_file():
                return urlopen(request, timeout=30, context=ssl.create_default_context(cafile=bundle))
    return urlopen(request, timeout=30)


def checksum():
    with download("SHA256SUMS.txt") as response:
        sums = response.read(65537)
    matches = re.findall(rb"^([a-fA-F0-9]{64}) [ *]sh1dsi\.nds\r?$", sums, re.M)
    if len(sums) > 65536 or len(matches) != 1:
        raise ValueError("Expected exactly one sh1dsi.nds checksum in SHA256SUMS.txt.")
    return matches[0].decode().lower()


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def stage_rom(path, local_rom, check_cancel):
    """The caller owns the temporary directory and commits only after success."""
    expected = sha256(local_rom) if local_rom else checksum()
    check_cancel()
    with (local_rom.open("rb") if local_rom else download(ROM)) as source, path.open("xb") as output:
        while chunk := source.read(65536):
            check_cancel()
            output.write(chunk)
    if not path.stat().st_size or sha256(path) != expected:
        raise ValueError("ROM SHA-256 verification failed. Check the source and retry.")
    return expected
