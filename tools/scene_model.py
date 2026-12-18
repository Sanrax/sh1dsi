"""Pack animated 18-bone scene characters for the shared actor renderer."""
import struct

from harry import mesh_geometry


def scene_model(disc, model, animation, tag, count, variant=lambda *_: 0):
    anm = disc.read(f"ANIM/{animation}.ANM")
    offset, rotations, translations, stride, bones, _, active, _, frames, shift, bias = struct.unpack_from(
        "<HBBHBBIIHBB", anm)
    if (rotations, translations, stride, bones, active, frames, shift, bias) != (17, 1, 156, 18, 0xffffffff, count, 2, 255):
        raise ValueError("unexpected scene actor animation")
    tim = disc.read(f"CHARA/{model}.TIM")
    if (struct.unpack_from("<III4H", tim) != (16, 8, 332, 0, 0, 16, 10) or
            struct.unpack_from("<I4H", tim, 340) != (16396, 0, 0, 64, 128)):
        raise ValueError("unexpected scene actor skin")
    vertices, groups = mesh_geometry(disc.read(f"CHARA/{model}.ILM"), variant, 10)
    # Share identical bind positions on the same bone across meshes.
    # UVs belong to the corners and remain independent.
    unique = {}
    batches = bytearray()
    for (palette, sides), stream in sorted(groups.items()):
        batches.extend(struct.pack("<BBH", palette, sides, len(stream)//4))
        for index, u, v in struct.iter_unpack("<HBB", stream):
            vertex = unique.setdefault(vertices[index], len(unique))
            batches.extend(struct.pack("<HBB", vertex, u, v))
    if len(unique) > 416:
        raise ValueError("scene model exceeds the actor vertex buffer")
    return (struct.pack("<4sHHI", tag, len(unique), len(groups), sum(len(g)//4 for g in groups.values())) +
            anm[20:20+6*bones] + anm[offset:offset+stride*frames] +
            b"".join(struct.pack("<3hH", *v) for v in unique) + batches + tim[20:340] + tim[352:16736])
