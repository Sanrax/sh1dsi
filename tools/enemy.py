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


def stalker_collision(overlay, frame_count):
    # MAP1_S00 s_CharaKeyframe tables in sym.map1_s00.txt.
    # Stalker_CollisionUpdate uses these stretches of the CLD2 timeline.
    tracks = (
        (50, 69, 0x800DC020, True),        # Swipe.
        (70, 95, 0x800DB648, False),       # Both leg holds use one key.
        (96, 106, 0x800DBAA8, True),       # Release.
        (107, 128, 0x800DC020+20*20, True), # Rise from back.
        (129, 157, 0x800DC368, True),       # Rise from front.
        (323, 332, 0x800DBD78, False),      # Face down.
        (339, 345, 0x800DB710, True),       # Death and flinch on front.
        (353, 361, 0x800DB65C, True),       # Death and flinch on back.
        (362, 377, 0x800DB828, True),      # Recoil.
        (378, 393, 0x800DB968, True),      # Rear recoil and start of fall.
        (395, 406, 0x800DBB84+20, True),   # Anim 24 starts at its second collision key.
        (408, 417, 0x800DBC88+20, True),   # Fall forward.
        (418, 426, 0x800DBD64, False),      # Face up.
        (461, 476, 0x800DBEE0, True),      # Grab.
        (477, 506, 0x800DC9BC, True),      # Walk and chase.
    )
    keys = bytearray()
    indices = bytearray([255])*frame_count
    for first, last, address, animated in tracks:
        count = last-first+1
        start = address-0x800c9578
        key = len(keys)//20
        length = 20*(count if animated else 1)
        track = overlay[start:start+length]
        if len(track) != length:
            raise ValueError("incomplete Grey Child collision keys")
        keys.extend(track)
        indices[first:last+1] = bytes(range(key, key+count)) if animated else bytes([key])*count
    return keys, indices


def courtyard_enemies(disc):
    slots = (2, 3)
    overlay = disc.read("VIN/MAP1_S00.BIN")
    spawn = spawn_records(overlay, slots, (3,))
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
    keys, indices = stalker_collision(overlay, frames)
    data = bytearray(struct.pack("<4sHHIHBBIHH", b"SHEF", len(vertices), len(groups),
                                 sum(len(g)//4 for g in groups.values()), len(slots), 3, 8,
                                 len(samples), len(keys)//20, 0))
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
    return data + tim[20:148] + tim[160:8352] + damage_frames(overlay, harry) + struggle + tones + samples + keys + indices
