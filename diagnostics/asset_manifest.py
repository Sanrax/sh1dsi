"""Exercise the host packager and native boot checker on synthetic files."""
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(sys.argv[1]).resolve() / "tools"))
from asset_manifest import NAME, manifest_bytes, verify

boot_check = str(Path(sys.argv[2]).resolve())
with TemporaryDirectory() as tmp:
    directory = Path(tmp)
    files = {"first.dat": b"TESTfirst payload", "second.dat": b"TESTsecond payload"}
    for name, payload in files.items():
        (directory / name).write_bytes(payload)
    manifest = manifest_bytes(files)
    index = directory / NAME
    index.write_bytes(manifest)
    run([boot_check, directory], check=True)
    assert verify(directory) == 2

    asset = directory / "second.dat"
    asset.write_bytes(files[asset.name][:-1])
    run([boot_check, directory, asset.name], check=True)
    try:
        verify(directory)
    except ValueError:
        pass
    else:
        raise AssertionError("host packager accepted a short file")

    asset.write_bytes(files[asset.name][:-1] + b"?")
    # Full CRC belongs to packaging. The boot checker reads the header and size.
    run([boot_check, directory], check=True)
    try:
        verify(directory)
    except ValueError:
        pass
    else:
        raise AssertionError("host packager accepted a changed body")

    asset.write_bytes(b"ABCD" + files[asset.name][4:])
    run([boot_check, directory, asset.name], check=True)
    asset.write_bytes(files[asset.name])

    index.write_bytes(manifest[:-1])
    run([boot_check, directory, NAME], check=True)
    index.write_bytes(manifest[:4] + bytes((255, 0)) + manifest[6:])
    run([boot_check, directory, NAME], check=True)
    for case in (b"", b"SHMF"):
        index.write_bytes(case)
        run([boot_check, directory, NAME], check=True)

print("Verified manifest version, truncation, file size, prefix and host checksum.")
