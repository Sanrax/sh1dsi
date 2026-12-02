"""Check the USA 1.1 transition asset against the school door routes."""
import argparse
from pathlib import Path
import struct
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("cue", type=Path)
parser.add_argument("asset", type=Path)
parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[1])
args = parser.parse_args()
sys.path.insert(0, str(args.repo.resolve() / "tools"))
from disc import open_disc
from room import map_transitions

with open_disc(args.cue) as disc:
    data = map_transitions(disc)
assert data == args.asset.read_bytes()
magic, version, count = struct.unpack_from("<4sHH", data)
assert (magic, version, count) == (b"SHTR", 1, 247)
transitions = {}
for sx, sz, dx, dz, source, arrival, rail, reserved in struct.iter_unpack("<4i4B", data[8:]):
    assert not reserved and rail in (0, 1)
    transitions[source, arrival, sx, sz, dx, dz] = rail
assert len(transitions) == count and sum(transitions.values()) == 99
# MAP1_S01 events 20/21, 64/65, and 66/67.
for sx, sz, dx, dz, rail_in, rail_out in (
    (-210534, 292864, -61030, 784384, 1, 1),
    (-261324, 396492, -118374, 790937, 1, 0),
    (-403865, 396492, -131481, 790937, 1, 0),
):
    assert transitions[4, 4, sx, sz, dx, dz] == rail_in
    assert transitions[4, 4, dx, dz, sx, sz] == rail_out
print(f"Verified {count} transitions and both directions of the three hall doors.")
