"""Convert enemy encounters from the USA 1.1 disc."""
import struct

from arena import damage_frames
from room import MAP_NAMES
from harry import mesh_geometry
from vab import convert_tones


def town_spawns(overlay, species):
    # MAP2_S00 func_800EE5D0 copies 32 s_SpawnInfo records from
    # D_800F1CAC. D_800F1CA8 selects the corresponding save mask.
    base = 0x800F1CAC - 0x800C9578
    actors = struct.unpack_from("<2b", overlay, 0x24c)
    if actors != (2, 4) or overlay[base-4:base-1] != bytes(range(3)):
        raise ValueError("unexpected Old Town encounter groups")
    half = actors.index(species)
    result = bytearray()
    for group, expected in enumerate(((15, 16), (11, 16), (6, 4))):
        records = bytearray()
        for slot in range(16*half, 16*half+16):
            x, actor, yaw, step, minimum, z = struct.unpack_from(
                "<ibBBBi", overlay, base+12*(32*group+slot))
            if not step:
                continue
            if actor or minimum not in (0, 1, 15) or (step > 11 if species == 2 else step != 3):
                raise ValueError(f"invalid Old Town group {group} slot {slot}")
            records.extend(struct.pack("<iiHBBb3x", x, z, yaw*16, slot, step, -1 if minimum == 15 else minimum))
        if len(records) != 16*expected[half]:
            raise ValueError(f"incomplete Old Town group {group}")
        result.extend(struct.pack("<H", expected[half]))
        result.extend(records)
    return result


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
    overlay = disc.read("VIN/MAP1_S00.BIN")
    return stalker_encounter(disc, 3, spawn_records(overlay, (2, 3), (3,)), overlay,
                             "HB_M1S00", "MEP100", 689, 801)


def alley_enemies(disc):
    # MapEvent_GreyChildrenSpawn uses step 5 while hidden. The final
    # MapEvent_CutsceneAlleyNightmare callback switches all three to step 6.
    positions = ((-252, 223, 2048), (-254, 221, 1536), (-259, 232, 0))
    spawn = b"".join(struct.pack("<iiHBBb3x", x*4096, z*4096, yaw, slot, 6, -1)
                     for slot, (x, z, yaw) in enumerate(positions))
    return stalker_encounter(disc, 0, spawn, disc.read("VIN/MAP0_S00.BIN"),
                             "HB_M0S00", "MAP000", 678, 790)


def stalker_encounter(disc, map_id, spawn, overlay, animation, bank, death_start, grab_start):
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

    # g_Vab_InfoTable maps Stalker effects 1363–1366 to program 3, notes 49–52.
    samples = bytearray()
    tones = convert_tones(disc.read(f"SND/{bank}.VAB"), [(3, note, 127) for note in range(49, 53)], samples)
    keys, indices = stalker_collision(disc.read("VIN/MAP1_S00.BIN"), frames)
    if any(keys[i:i+20] not in overlay for i in range(0, len(keys), 20)):
        raise ValueError("incompatible Grey Child collision track")
    data = bytearray(struct.pack("<4sHHIHBBIHH", b"SHEF", len(vertices), len(groups),
                                 sum(len(g)//4 for g in groups.values()), len(spawn)//16, map_id, 8,
                                 len(samples), len(keys)//20, 0))
    data.extend(spawn)
    data.extend(anm[20:20+bones*6])
    data.extend(motion)
    for vertex in vertices:
        data.extend(struct.pack("<3hH", *vertex))
    for (palette, sides), corners in sorted(groups.items()):
        data.extend(struct.pack("<BBH", palette, sides, len(corners)//4))
        data.extend(corners)
    harry = disc.read(f"ANIM/{animation}.ANM")
    struggle = harry[(grab_start-676)*156:(grab_start-676+72)*156]
    if len(struggle) != 72*156:
        raise ValueError("incomplete Harry leg-grab animations")
    damage = damage_frames(overlay, harry, death_start=death_start)
    return data + tim[20:148] + tim[160:8352] + damage + struggle + tones + samples + keys + indices


def bird_model(disc):
    from scene_model import animated_model
    return animated_model(disc, "BIRD", "BIRD", "REBIRD", b"SHAS", 524, lambda *_: 0, 17, 1, 0, 128, 6)


def air_screamer(disc, map_id, spawn, animation, bank, death_start):
    model = bird_model(disc)
    # USA g_Vab_InfoTable 1376–1383. The original map banks share program 2.
    samples = bytearray()
    tones = convert_tones(disc.read(f"SND/{bank}.VAB"),
                          [(2, note, 97 if note == 53 else 127) for note in (48, 49, 50, 51, 55, 52, 54, 53)],
                          samples)
    overlay = disc.read(f"VIN/{MAP_NAMES[map_id]}.BIN")
    damage = damage_frames(overlay, disc.read(f"ANIM/{animation}.ANM"), death_start=death_start)
    header = struct.pack("<4sHHIHBBIHH", b"SHEF", 0, 0, 0, len(spawn)//16, map_id, 2, len(samples), 0, 0)
    return header + spawn + damage + tones + samples + model


def cafe_enemy(disc):
    # MAP0_S01 manually spawns slot zero in step 12, then activates it at the last DMS key.
    spawn = struct.pack("<iiHBBbBh", 0, 0, 0, 0, 12, -1, 1, 0)
    return air_screamer(disc, 1, spawn, "HB_M0S01", "MAP001", 678)
