"""Convert the MAP1_S03 locker body into room-local animation keyframes."""

from collections import defaultdict
import struct

from vab import convert_tones


def dead_keyframes(anm, vertices):
    offset, rot, trans, stride, count, _, flags, size, keyframes, scale, root_y = struct.unpack_from(
        "<HBBHBBIIHBB", anm)
    if (rot, trans, stride, count, flags, size, keyframes, scale, root_y) != (6, 1, 57, 7, 0xffffffff, 1376, 17, 1, 0):
        raise ValueError("unexpected DEAD animation layout")
    bones = [struct.unpack_from("<6b", anm, 20+6*i) for i in range(count)]
    identity = ((4096, 0, 0), (0, 4096, 0), (0, 0, 4096))

    def dot(row, point):
        return sum(a*b for a, b in zip(row, point, strict=True)) >> 12

    out = bytearray()
    for index in range(keyframes):
        values = struct.unpack_from("<57b", anm, offset+index*stride)
        matrices = [(identity, (0, 0, 0))]
        for i, (parent, rotation, translation, *rest) in enumerate(bones[1:], 1):
            if not 0 <= parent < i or not 0 <= rotation < rot or translation not in (-1, 0):
                raise ValueError("invalid DEAD bone hierarchy")
            rows, position = matrices[parent]
            start = 3+9*rotation
            local = tuple(v*2 for v in (values[:3] if translation == 0 else rest))
            columns = [tuple(values[start+3*r+c]*32 for r in range(3)) for c in range(3)]
            composed = tuple(tuple(dot(row, col) for col in columns) for row in rows)
            matrices.append((composed, tuple(a+dot(row, local) for a, row in zip(position, rows, strict=True))))
        for x, y, z, bone in vertices:
            rows, position = matrices[bone]
            px, py, pz = (a+dot(row, (x, y, z)) for a, row in zip(position, rows, strict=True))
            # Original spawn is (-61.55, 0, 20.75), facing east, in SUFE00.
            out.extend(struct.pack("<3h", ((int(-61.55*4096)>>4)+60*256+pz)*8,
                                   -py*8, (px-192)*8))
    return out


def locker_body_data(disc):
    model = disc.read("CHARA/DEAD.ILM")
    _, count, headers, order = struct.unpack_from("<4I", model, 4)
    if model[:4] != bytes((48, 6, 0, 1)) or count != 6:
        raise ValueError("unexpected DEAD model")
    slots = {}
    vertices = []
    groups = defaultdict(bytearray)
    for index in model[order:order+count]:
        name, meshes, base, _, _, mesh = struct.unpack_from("<8s4BI", model, headers+16*index)
        bone = int(name[:2])
        if meshes != 1 or not 1 <= bone <= 6:
            raise ValueError("unexpected DEAD mesh")
        faces, verts, _, _, prim, xy, z, _, _ = struct.unpack_from("<4B5I", model, mesh)
        for i in range(verts):
            slots[base+i] = len(vertices)
            vertices.append((*struct.unpack_from("<2h", model, xy+4*i),
                             *struct.unpack_from("<h", model, z+2*i), bone))
        for i in range(faces):
            face = model[prim+20*i:prim+20*i+20]
            palette = int.from_bytes(face[2:4], "little") >> 6
            if face[7] or palette >= 2:
                raise ValueError("unexpected DEAD material")
            sides = 3 if face[15] == 255 else 4
            indices = [slots[i] for i in face[12:12+sides]]
            if sides == 3:
                polygons = ((0, 1, 2),)
            elif len({vertices[i][3] for i in indices}) > 1:
                polygons = ((0, 1, 2), (1, 3, 2))
            else:
                polygons = ((0, 1, 3, 2),)
            for polygon in polygons:
                for i in polygon:
                    o = (0, 4, 8, 10)[i]
                    u, v = face[o:o+2]
                    if v >= 128:
                        raise ValueError("DEAD texture coordinate outside page")
                    groups[palette, len(polygon)].extend(struct.pack("<H2B", indices[i], u, v))

    tim = disc.read("CHARA/DEAD.TIM")
    image = 8+struct.unpack_from("<I", tim, 8)[0]
    if image != 84 or struct.unpack_from("<I4H", tim, image) != (16396, 0, 0, 64, 128):
        raise ValueError("unexpected DEAD atlas")
    poses = dead_keyframes(disc.read("ANIM/DEAD.ANM"), vertices)
    batches = b"".join(struct.pack("<BBH", row, sides, len(corners)//4) + corners
                       for (row, sides), corners in sorted(groups.items()))
    samples = bytearray()
    # MEP103 effects 1460 (door opening), 1434 (metal), and 1466 (fall).
    tones = convert_tones(disc.read("SND/MEP103.VAB"), [(0, 50, 127), (0, 55, 127), (0, 76, 64)], samples)
    return (struct.pack("<HHI", len(vertices), len(groups), len(samples)) + tim[image+12:image+16396]
            + tim[20:image] + poses + batches + tones + samples)
