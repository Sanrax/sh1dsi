"""Convert MAP2_S01 dialogue, motion and camera data from the USA 1.1 disc."""
# SPDX-License-Identifier: GPL-3.0-only
# DMS hold ranges follow silent-hill-decomp's Dms_KeyframeIdxGet.
# Copyright (C) 2026 shdecompilations
import struct

from harry import mesh_geometry
from pickup import prompt_data
from xa import stereo_xa


def church_transforms(disc):
    data = disc.read("ANIM/CHRC.DMS")
    _, characters, segments, _, frames, offsets, x, y, z, entries = struct.unpack_from("<4BII3iI", data)
    if (characters, segments, frames, entries) != (2, 5, 254, 44):
        raise ValueError("unexpected Balkan Church DMS layout")
    cuts = list(struct.iter_unpack("<2h", data[offsets:offsets+segments*4]))
    if cuts != [(0, 1), (1, 23), (24, 118), (142, 24), (166, 88)]:
        raise ValueError("unexpected Balkan Church camera cuts")
    tracks = []
    for entry, expected in zip((28, entries, entries+16), (b"%CAM", b"HERO", b"DAHL"), strict=True):
        n, holds, _, name, start, keyframes = struct.unpack_from("<HBB4sII", data, entry)
        if name != expected or not n:
            raise ValueError("unexpected Balkan Church DMS track")
        ranges = list(struct.iter_unpack("<3h", data[start:start+6*holds]))
        camera = name == b"%CAM"
        size = 16 if camera else 12
        track = []
        for i in range(frames):
            key = i
            for first, last, hold in ranges:
                if i < first:
                    break
                if i <= last:
                    key = hold
                    break
                key -= last-first
            offset = keyframes+size*min(n-1, key)
            values = struct.unpack_from("<8h" if camera else "<6h", data, offset)
            position = (values[0]+x, values[1]+y, values[2]+z)
            track.append((*position, values[3]+x, values[4]+y, values[5]+z, values[7]) if camera
                         else (*position, values[4]))
        tracks.append(track)
    return b"".join(struct.pack("<15h", *camera, *harry, *dahlia)
                    for camera, harry, dahlia in zip(*tracks, strict=True))


def dahlia_frames(disc, vertices):
    data = disc.read("ANIM/DA.ANM")
    offset, rotations, translation, stride, bones, _, active, _, frames, scale, root_y = struct.unpack_from(
        "<HBBHBBIIHBB", data)
    if (rotations, translation, stride, bones, active, frames, scale, root_y) != (17, 1, 156, 18, 0xffffffff, 396, 2, 255):
        raise ValueError("unexpected Dahlia animation")
    bind = list(struct.iter_unpack("<6b", data[20:20+6*bones]))
    identity = ((4096, 0, 0), (0, 4096, 0), (0, 0, 4096))

    def dot(row, position):
        return sum(a*b for a, b in zip(row, position, strict=True)) >> 12

    poses = bytearray()
    for index in range(227):
        values = struct.unpack_from("<156b", data, offset+index*stride)
        matrices = [(identity, (0, 0, 0))]
        for i, (parent, rotate, translate, *rest) in enumerate(bind[1:], 1):
            if not 0 <= parent < i or not 0 <= rotate < rotations or translate not in (-1, 0):
                raise ValueError("invalid Dahlia bones")
            rows, position = matrices[parent]
            local = (4*values[0], 4*values[1]-root_y, 4*values[2]) if translate == 0 else tuple(4*v for v in rest)
            start = 3+9*rotate
            columns = [tuple(values[start+3*r+c]*32 for r in range(3)) for c in range(3)]
            rotation = tuple(tuple(dot(row, col) for col in columns) for row in rows)
            matrices.append((rotation, tuple(a+dot(row, local) for a, row in zip(position, rows, strict=True))))
        for x, y, z, bone in vertices:
            rows, position = matrices[bone]
            px, py, pz = (a+dot(row, (x, y, z)) for a, row in zip(position, rows, strict=True))
            poses.extend(struct.pack("<3h", 8*px, -8*py, -8*pz))
    return poses


def dahlia_data(disc):
    model = disc.read("CHARA/DARIA.ILM")
    if struct.unpack_from("<I", model, 8)[0] != 22:
        raise ValueError("unexpected Dahlia meshes")

    def hand_variant(index, _):
        # Variant 1 is the bare hand. Variant 3 holds the Flauros.
        return {0: 32, 1: None, 2: None, 3: 16}.get(index, 0)

    vertices, groups = mesh_geometry(model, hand_variant, 11)
    skin = disc.read("CHARA/DARIA.TIM")
    if struct.unpack_from("<III4H", skin) != (16, 8, 364, 0, 0, 16, 11) or \
            struct.unpack_from("<I4H", skin, 372) != (16396, 0, 0, 64, 128):
        raise ValueError("unexpected Dahlia skin")
    motion = disc.read("ANIM/HB_M2S01.ANM")[(678-676)*156:(749-676)*156]
    if len(motion) != 71*156:
        raise ValueError("incomplete church animation")
    batches = b"".join(struct.pack("<BBH", palette, sides, len(stream)//4)+stream
                       for (palette, sides), stream in sorted(groups.items()))
    lines = b"".join(prompt_data(disc, n, choices=False, map_bearings=True, subtitle=True, church=True)
                     for n in range(15, 35))
    return (struct.pack("<4sHHI", b"SHDC", len(vertices), len(groups),
                        sum(len(c)//4 for c in groups.values())) +
            church_transforms(disc) + motion + skin[20:372] + skin[384:16768] +
            dahlia_frames(disc, vertices) + batches + lines)


def dahlia_voices(disc):
    # MAP2_S01 commands 104E, 1039, ... 104A select these USA XA bank 2
    # ranges. The counts stop at the original end-of-record markers.
    ranges = (
        (1893, 33, 14, 5), (4, 98, 10, 4), (1942, 27, 14, 6), (1684, 36, 13, 4),
        (1546, 44, 12, 2), (2157, 16, 15, 5), (1919, 29, 14, 7), (1308, 47, 12, 4),
        (1565, 41, 13, 5), (1972, 21, 14, 4), (613, 66, 11, 5), (1646, 37, 13, 6),
        (7, 74, 10, 7), (1135, 61, 12, 7), (788, 65, 11, 4), (1141, 53, 12, 5),
        (614, 65, 11, 6), (1155, 50, 11, 3), (5, 76, 10, 5), (1623, 37, 13, 7),
    )
    audio = [stereo_xa(disc.track, 0xa227+lba, sectors, file, channel)
             for lba, sectors, file, channel in ranges]
    return struct.pack("<4s20I", b"SHDV", *(len(line)//2 for line in audio)) + b"".join(audio)
