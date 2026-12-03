"""Convert the MAP1_S00 courtyard encounter from the USA 1.1 disc."""
import struct

from arena import damage_frames
from harry import mesh_geometry
from vab import convert_tones


def spawn_records(overlay, slots, easy_disabled):
    # s_MapOverlayHdr starts four bytes after the overlay load address.
    groups = struct.unpack_from("<2b", overlay, 0x24c)
    result = bytearray()
    for slot in slots:
        x, actor, yaw, flags, minimum, z = struct.unpack_from("<ibBBBi", overlay, 0x250+12*slot)
        actor = actor if actor > 0 else groups[slot//16]
        minimum = ((minimum & 15)^8)-8
        if actor != 8 or not flags or minimum not in (-1, 0, 1):
            raise ValueError("unexpected Grey Child spawn")
        # Map_WorldObjectsInit disables selected spawns on Easy.
        if slot in easy_disabled:
            minimum = max(minimum, 0)
        result.extend(struct.pack("<iiHBBb3x", x, z, yaw*16, slot, flags, minimum))
    return result


def courtyard_enemies(disc):
    slots = (2, 3)
    spawn = spawn_records(disc.read("VIN/MAP1_S00.BIN"), slots, (3,))
    vertices, groups = mesh_geometry(disc.read("CHARA/CLD3.ILM"), lambda *_: 0, 4)
    anm = disc.read("ANIM/CLD2.ANM")
    offset, rotations, translations, stride, bones, _, _, _, frames, scale, root_y = struct.unpack_from(
        "<HBBHBBIIHBB", anm)
    if (rotations, translations, stride, bones, frames, scale, root_y) != (15, 1, 138, 16, 507, 1, 0):
        raise ValueError("unexpected Grey Child animation")
    motion = anm[offset:offset+frames*stride]
    if len(motion) != frames*stride:
        raise ValueError("incomplete Grey Child animation")
    tim = disc.read("CHARA/CLD3.TIM")
    if (struct.unpack_from("<III4H", tim) != (16, 8, 140, 0, 0, 16, 4) or
            struct.unpack_from("<I4H", tim, 148) != (8204, 0, 0, 32, 128)):
        raise ValueError("unexpected Grey Child skin")

    # MAP1_S00 ambience task 172 loads MEP100. g_Vab_InfoTable maps
    # Stalker effects 1363–1366 to program 3, notes 49–52.
    samples = bytearray()
    tones = convert_tones(disc.read("SND/MEP100.VAB"), [(3, note, 127) for note in range(49, 53)], samples)
    data = bytearray(struct.pack("<4sHHIHBBI", b"SHED", len(vertices), len(groups),
                                 sum(len(g)//4 for g in groups.values()), len(slots), 3, 8, len(samples)))
    data.extend(spawn)
    data.extend(anm[20:20+bones*6])
    data.extend(motion)
    for vertex in vertices:
        data.extend(struct.pack("<3hH", *vertex))
    for (palette, sides), corners in sorted(groups.items()):
        data.extend(struct.pack("<BBH", palette, sides, len(corners)//4))
        data.extend(corners)
    harry = disc.read("ANIM/HB_M1S00.ANM")
    struggle = harry[(801-676)*156:(873-676)*156]
    if len(struggle) != 72*156:
        raise ValueError("incomplete Harry leg-grab animations")
    return data + tim[20:148] + tim[160:8352] + damage_frames(harry) + struggle + tones + samples
