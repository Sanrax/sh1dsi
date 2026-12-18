"""Pack animated characters for the shared actor renderer."""
import struct

from harry import mesh_geometry


def scene_model(disc, model, animation, tag, count, variant=lambda *_: 0):
    return animated_model(disc, model, animation, model, tag, count, variant, 18, 2, 255, 256, 10)


def ordered_rig(data):
    # BIRD's wing parent comes after its children. Keep motion channel
    # indices intact and put parents first for the single-pass pose builder.
    rows = list(struct.iter_unpack("<6b", data))
    order = {0: 0}
    result = bytearray(data[:6])
    while len(order) < len(rows):
        for index, (parent, *channels) in enumerate(rows):
            if index not in order and parent in order:
                order[index] = len(order)
                result.extend(struct.pack("<6b", order[parent], *channels))
                break
        else:
            raise ValueError("invalid actor hierarchy")
    return result, order


def animated_model(disc, model, animation, skin, tag, count, variant, bones, shift, bias, width, palettes):
    anm = disc.read(f"ANIM/{animation}.ANM")
    offset, rotations, translations, stride, n, _, active, _, frames, scale, root = struct.unpack_from(
        "<HBBHBBIIHBB", anm)
    if (rotations, translations, stride, n, active, frames, scale, root) != (
            bones-1, 1, (bones-1)*9+3, bones, 0xffffffff, count, shift, bias):
        raise ValueError("unexpected scene actor animation")
    tim = disc.read(f"CHARA/{skin}.TIM")
    image = 20+palettes*32
    size = width*64
    if (struct.unpack_from("<III4H", tim) != (16, 8, image-8, 0, 0, 16, palettes) or
            struct.unpack_from("<I4H", tim, image) != (size+12, 0, 0, width//4, 128)):
        raise ValueError("unexpected scene actor skin")
    vertices, groups = mesh_geometry(disc.read(f"CHARA/{model}.ILM"), variant, palettes)
    rig, order = ordered_rig(anm[20:20+6*bones])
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
            rig + anm[offset:offset+stride*frames] +
            b"".join(struct.pack("<3hH", x, y, z, order[bone]) for x, y, z, bone in unique) + batches + tim[20:image] + tim[image+12:image+12+size])
