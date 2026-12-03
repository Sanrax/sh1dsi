"""Convert the original equipped weapon, hand, motion and sound bank."""

import struct

from vab import convert_tones


def hand_mesh(model, name, palette):
    _, count, directory = struct.unpack_from("<III", model, 4)
    for index in range(count):
        label, meshes, base, _, _, ptr = struct.unpack_from("<8s4BI", model, directory+16*index)
        if label.rstrip(b"\0") == name:
            break
    else:
        raise ValueError(f"missing {name!r} model")
    faces, vertices, _, _, prim, xy, z, _, _ = struct.unpack_from("<4B5I", model, ptr)
    if meshes != 1 or base:
        raise ValueError(f"unexpected {name!r} mesh")
    triangles, quads = bytearray(), bytearray()
    for i in range(faces):
        face = model[prim+20*i:prim+20*(i+1)]
        if face[7] or int.from_bytes(face[2:4], "little") >> 6 != palette:
            raise ValueError(f"unexpected {name!r} material")
        output = triangles if face[15] == 255 else quads
        for corner in ((0, 1, 2) if face[15] == 255 else (0, 1, 3, 2)):
            vertex = face[12+corner]
            uv = (0, 4, 8, 10)[corner]
            if vertex >= vertices or face[uv+1] >= 192:
                raise ValueError(f"unexpected {name!r} vertex")
            output.extend(model[xy+4*vertex:xy+4*(vertex+1)])
            output.extend(model[z+2*vertex:z+2*(vertex+1)])
            output.extend(face[uv:uv+2])
    return triangles, quads


def firearm_data(disc, name, animation, last_frame, palette, bank):
    # FS_BUFFER_12 starts at Harry keyframe 568. Both weapons aim at 570.
    stride = 156
    source = disc.read(f"ANIM/{animation}.ANM")
    motion = source[(570-568)*stride:(last_frame+1-568)*stride]
    if len(motion) != (last_frame-570+1)*stride:
        raise ValueError(f"incomplete {name} animation")
    grip_tri, grip_quad = hand_mesh(disc.read("CHARA/HERO.ILM"), b"10RHAND3", 8)
    gun_tri, gun_quad = hand_mesh(disc.read(f"ITEM/{name}.PLM"), name.encode("ascii"), palette)
    counts = tuple(len(mesh)//8 for mesh in (grip_tri, grip_quad, gun_tri, gun_quad))
    samples = bytearray()
    tones = convert_tones(disc.read(f"SND/{bank}.VAB"), ((0, 48, 64), (0, 49, 64), (0, 50, 64)), samples)
    return (struct.pack("<4sI4H", b"SHWG", len(samples), *counts) + motion +
            grip_tri + grip_quad + gun_tri + gun_quad + tones + samples)
