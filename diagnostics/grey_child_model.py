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
    args = parser.parse_args()
    with open_disc(args.cue) as disc:
        args.output.write_bytes(read_model(disc))
