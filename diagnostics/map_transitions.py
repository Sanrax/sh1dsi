"""Check the USA 1.1 transition asset against the school door routes."""
import argparse
from pathlib import Path
import struct
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("cue", type=Path)
parser.add_argument("asset", type=Path)
parser.add_argument("--interactions", type=Path)
parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[1])
args = parser.parse_args()
sys.path.insert(0, str(args.repo.resolve() / "tools"))
from disc import open_disc
from room import map_interactions, map_transitions

with open_disc(args.cue) as disc:
    data = map_transitions(disc)
    interactions = map_interactions(disc) if args.interactions else None
assert data == args.asset.read_bytes()
magic, version, count = struct.unpack_from("<4sHH", data)
assert (magic, version, count) == (b"SHTR", 5, 254)
transitions = {}
marks = {}
offset = 8 + count*24
records = list(struct.iter_unpack("<4i4BHH", data[8:offset]))
link_count, = struct.unpack_from("<H", data, offset)
links = list(struct.iter_unpack("<HBB", data[offset+2:]))
assert len(links) == link_count == 152
assert len(set(idx for idx, _, _ in links)) == link_count
latches = set()
for i, (idx, room, extent) in enumerate(links):
    reverse, other, back = links[i ^ 1]
    route, dest = records[idx], records[reverse]
    assert route[:4] == dest[2:4] + dest[:2] and room != other
    assert route[4] == route[5] == dest[4] and not (route[7] & 63)
    assert extent & 63 and route[8] == dest[8]
    if extent >> 6:
        assert (back >> 6) + (extent >> 6) == 3
        assert bool(route[9]) == (extent >> 6 == 1)
        latches.add(route[8])
assert latches == {1071, 1081, 1149, 1155, 1159, 1223, 1245}
assert set(range(58, 78)) <= {room for _, room, _ in links}
print(f"Verified {link_count//2} reciprocal door pairs, including {len(latches)} one-sided latches.")
for sx, sz, dx, dz, source, arrival, flags, heading, opened, locked in records:
    marks[source, sx, sz] = (opened, locked)
    sound = flags >> 3
    assert sound < 25 and flags & 6 != 6
    transitions[source, arrival, sx, sz, dx, dz] = (flags & 7, heading, sound)
assert marks[4, -417792, 97075] == (1225, 0)
assert marks[6, -197427, 294502] == (1301, 1300)
assert marks[5, 443187, 194764] == (1201, 1200)
assert len(transitions) == count and sum(flags & 1 for flags, _, _ in transitions.values()) == 99
# MAP0_S00 points 18 and 20 are one-way gates. Point 22 returns to the dark layout.
assert transitions[0, 1, -25395, 657408, 8192, 1111654] == (0, 192, 0)
assert transitions[0, 0, -233472, 192512, -396492, 1011712] == (2, 64, 4)
assert transitions[0, 0, -450560, 918323, -1105920, 1048576] == (2, 128, 4)
assert transitions[0, 0, -1105920, 1048576, -778240, 919142] == (2, 0, 4)
assert transitions[0, 0, -778240, 919142, -1105920, 1048576] == (2, 128, 4)
# MAP1_S01 events 20/21, 64/65, and 66/67.
for sx, sz, dx, dz, rail_in, rail_out in (
    (-210534, 292864, -61030, 784384, 1, 1),
    (-261324, 396492, -118374, 790937, 1, 0),
    (-403865, 396492, -131481, 790937, 1, 0),
):
    assert transitions[4, 4, sx, sz, dx, dz][0] & 1 == rail_in
    assert transitions[4, 4, dx, dz, sx, sz][0] & 1 == rail_out
# The street routes use destination points with no inward offset. The
# south-hall door uses point 19 with an inward offset and a south heading.
assert transitions[10, 9, -1175552, -740556, 405913, 68403] == (0, 0, 2)
assert transitions[10, 9, -1175552, -734003, 413286, 68403] == (0, 0, 2)
assert transitions[9, 9, 573440, 75366, 409600, 95027] == (2, 128, 2)
# Verify representative SFX_PAIRS indices from the decompiled event tables.
for key, pair in (
    ((4, 4, -417792, 97075, -116326, 75366), 1),
    ((4, 4, -210534, 292864, -61030, 784384), 2),
    ((6, 6, -210534, 292864, -61030, 784384), 13),
    ((3, 3, -53657, -279756, -409600, -242483), 3),
    ((3, 5, -573440, -249036, -54476, -278937), 3),
    ((5, 5, 443187, 194764, 443187, 194560), 8),
    ((10, 10, -704512, -597606, 229376, 1564672), 11),
    ((5, 5, 219545, -70451, 258867, -244121), 12),
    ((6, 6, -231833, -70451, -124108, -45056), 14),
    ((9, 9, 219545, -70451, 93388, -79872), 17),
):
    assert transitions[key][2] == pair
print(f"Verified {count} transitions, the hall and lobby arrival poses, and the original door sound pairs.")


if interactions is not None:
    assert interactions == args.interactions.read_bytes()
    assert struct.unpack_from("<4sHHI", interactions) == (b"SHIE", 2, 26, 28)
    # Check the positions, original cardinal headings and facing widths
    # against the pre-migration interactions.
    assert list(struct.iter_unpack("<iiBBBB", interactions[12:12+26*12])) == [
        (84377, -71680, 2, 5, 1, 6),
        (-409600, -242483, 20, 6, 2, 6),
        (-68812, -72089, 36, 0, 0, 5),
        (-69632, -71680, 36, 0, 1, 3),
        (-42598, -72089, 36, 1, 0, 8),
        (-42598, -72089, 36, 1, 3, 8),
        (-43008, -52838, 36, 2, 3, 6),
        (247808, -241254, 49, 3, 1, 4),
        (247808, -250265, 49, 4, 1, 4),
        (409600, 583270, 26, 7, 2, 19),
        (-242483, 406323, 34, 8, 2, 6),
        (229376, 79052, 8, 9, 1, 9),
        (75489, 245760, 50, 10, 1, 8),
        (-240844, 74956, 38, 11, 3, 6),
        (548454, 75776, 13, 12, 0, 4),
        (-171212, 1417216, 57, 13, 3, 8),
        (20070, 1089126, 83, 14, 3, 4),
        (3276, 1103872, 83, 18, 1, 8),
        (252723, 575897, 9, 14, 3, 4),
        (475136, 1225113, 55, 14, 3, 5),
        (476364, 1223680, 55, 14, 2, 4),
        (-180838, 1414758, 57, 14, 0, 4),
        (75120, 57180, 56, 14, 2, 4),
        (95027, 595558, 7, 15, 3, 9),
        (-405504, 97075, 39, 16, 2, 9),
        (-408371, 81510, 39, 17, 3, 12),
    ]
    print("Verified 26 interaction points and their facing widths.")
