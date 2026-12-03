"""Build a private Grey Child mesh and animation fixture from a USA 1.1 CUE."""
import argparse
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from disc import open_disc
from harry import mesh_geometry


def read_model(disc):
    vertices, groups = mesh_geometry(disc.read("CHARA/CLD3.ILM"), lambda *_: 0, 4)
    if (len(vertices), len(groups), sum(len(data)//4 for data in groups.values())) != (132, 7, 713):
        raise ValueError("unexpected CLD3 mesh")
    anm = disc.read("ANIM/CLD2.ANM")
    offset, rot, trans, stride, bones, _, _, _, frames, scale, root_y = struct.unpack_from("<HBBHBBIIHBB", anm)
    if (rot, trans, stride, bones, frames, scale, root_y) != (15, 1, 138, 16, 507, 1, 0):
        raise ValueError("unexpected CLD2 animation")
    motion = anm[offset:offset+frames*stride]
    if len(motion) != frames*stride:
        raise ValueError("incomplete CLD2 animation")
    data = bytearray(anm[20:20+bones*6])
    data.extend(motion)
    for vertex in vertices:
        data.extend(struct.pack("<3hH", *vertex))
    for (palette, sides), corners in sorted(groups.items()):
        data.extend(struct.pack("<BBH", palette, sides, len(corners)//4))
        data.extend(corners)
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cue", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--encounter", type=Path, help="compare a converted courtyard encounter")
    args = parser.parse_args()
    with open_disc(args.cue) as disc:
        model = read_model(disc)
        if args.encounter:
            data = args.encounter.read_bytes()
            assert struct.unpack_from("<4sHHIHBBIHH", data) == (b"SHEF", 132, 7, 713, 2, 3, 8, 58128, 107, 0)
            assert struct.unpack_from("<iiHBBb3x", data, 24) == (-84377, -226508, 2048, 2, 3, -1)
            assert struct.unpack_from("<iiHBBb3x", data, 40) == (-67584, -237977, 3072, 3, 11, 0)
            assert model == data[56:56+len(model)]
            sound = 56+len(model)+4*16*2+8192+164*156
            assert len(data) == sound+48+58128+107*20+507
            rows = list(struct.iter_unpack("<IIHBB", data[sound:sound+48]))
            pitches = (393, 871, 1043, 884)
            assert [row[2] for row in rows] == [round(44100*pitch/4096) for pitch in pitches]
            assert rows[-1][0]+rows[-1][1] == 58128
        args.output.write_bytes(model)
