"""Extract Split Head's closed-head rig, animation and sounds."""
import struct

from harry import mesh_geometry
from vab import convert_tones


def split_head_data(disc):
    model = disc.read("CHARA/FAT.ILM")
    if struct.unpack_from("<I", model, 8)[0] != 35:
        raise ValueError("unexpected Split Head meshes")

    def head_variant(index, _):
        # WorldGfx_SplitHeadMeshSwap selects models 26–34 for the closed head.
        return None if 17 <= index <= 25 else 0

    vertices, groups = mesh_geometry(model, head_variant, 4)
    anm = disc.read("ANIM/FAT.ANM")
    offset, rotations, translations, stride, bones, _, active, _, frames, scale, root_y = struct.unpack_from(
        "<HBBHBBIIHBB", anm)
    if (rotations, translations, stride, bones, active, frames, scale, root_y) != (25, 3, 234, 25, 0xffffffff, 202, 2, 0):
        raise ValueError("unexpected Split Head animation")
    # Keep the attack and idle/walk blocks contiguous for native frame interpolation.
    motion = anm[offset+41*stride:offset+51*stride] + anm[offset+162*stride:offset+202*stride]
    if len(motion) != 50*stride:
        raise ValueError("incomplete Split Head animation")

    tim = disc.read("CHARA/FAT.TIM")
    if (struct.unpack_from("<III4H", tim) != (16, 8, 140, 0, 0, 16, 4) or
            struct.unpack_from("<I4H", tim, 148) != (8204, 0, 0, 32, 128)):
        raise ValueError("unexpected Split Head skin")
    palettes = list(struct.iter_unpack("<16H", tim[20:148]))
    if any(0 in clut for clut in palettes):
        raise ValueError("unexpected Split Head skin transparency")

    samples = bytearray()
    tones = convert_tones(disc.read("SND/MAP105.VAB"), ((0, 38, 64), (0, 36, 64)), samples)
    data = bytearray(struct.pack("<4sHHII", b"SHBH", len(vertices), len(groups),
                                 sum(len(g)//4 for g in groups.values()), len(samples)))
    data.extend(anm[20:20+6*bones])
    data.extend(motion)
    for vertex in vertices:
        data.extend(struct.pack("<3hH", *vertex))
    for (palette, sides), stream in sorted(groups.items()):
        data.extend(struct.pack("<BBH", palette, sides, len(stream)//4))
        data.extend(stream)
    return data + tim[20:148] + tim[160:160+8192] + tones + samples
