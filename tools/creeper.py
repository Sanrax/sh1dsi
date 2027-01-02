# SPDX-License-Identifier: GPL-3.0-only
# USA MAP1_S02/S03, Creeper_CollisionUpdate and CREEPER_ANIM_INFOS.
# Copyright (C) 2026 shdecompilations
import struct

from enemy import enemy_clip
from scene_model import animated_model
from vab import convert_tones


def school_creepers(disc, body):
    # chara_file_infos.c. Both floors use COC with independent spawn and sound banks.
    model = animated_model(disc, "COC", "COC", "COC", b"SHCO", 132, lambda *_: 0, 26, 0, 0, 128, 4)
    notes = []
    for effect in range(1424, 1428):
        offset = 0x800ACAA8-0x80024B60+6*(effect-1280)  # g_Vab_InfoTable.
        _, program, bank, note, minimum = struct.unpack_from("<HBBBb", body, offset)
        if (program, bank, note, minimum) != (4, 2, effect-1376, 0):
            raise ValueError("unexpected Creeper sound")
        notes.append((program, note, 127))
    # g_Items_WeaponAttackInfos[AttackType_Creeper]. Clip 2 starts at key 4.
    pos = 0x800AD4C8-0x80024B60+24*53
    strike = body[pos:pos+14]
    if body[pos+14:pos+17] != bytes((5, 2, 4)):
        raise ValueError("unexpected Creeper strike window")
    result = {}
    for scene, name, address, count in ((2, "creeper", 0x800E0D38, 10), (3, "uppercreeper", 0x800E0F78, 9)):
        overlay = disc.read(f"VIN/MAP1_S{scene:02d}.BIN")
        if struct.unpack_from("<2b", overlay, 0x24c) != (8, 11):
            raise ValueError("unexpected Creeper spawn group")
        rows = bytearray()
        for slot in range(16, 32):
            record = struct.unpack_from("<ibBBBi", overlay, 0x250+slot*12)
            if slot >= 16+count:
                if any(record):
                    raise ValueError("extra Creeper spawn")
                continue
            x, actor, yaw, flags, minimum, z = record
            if (actor or minimum != 15 or flags not in (0, 3, 12, 13) or
                    not (x or z) or max(abs(x), abs(z)) >= 1024*4096):
                raise ValueError("invalid Creeper spawn")
            rows.extend(struct.pack("<iiHBBb3x", x, z, yaw*16, slot, flags, -1))
        start = address-0x800C9578
        clips = bytearray()
        for clip in range(1, 18):
            speed, rate, first, last, link, _ = enemy_clip(overlay, start+32*clip, clip, 17, 132, max_blend=64)
            clips.extend(struct.pack("<ii4H", speed, rate, first, last, link, 0))
        # sharedData_800E0F78_1_s02 through sharedData_800E11BC_1_s02.
        keys = overlay[start+18*32:start+18*32+30*20]
        if len(keys) != 600:
            raise ValueError("truncated Creeper collision keys")
        for top, bottom, hit, aim, outer, inner, *offsets in struct.iter_unpack("<10h", keys):
            if (not -4096 <= top <= hit <= bottom <= 0 or not top <= aim <= bottom or not 0 < inner <= outer <= 4096 or
                    max(map(abs, offsets)) > 4096):
                raise ValueError("invalid Creeper collision key")
        # Player_ExtraStateSet selects states 214/215 for the two foot reactions.
        infos, states = (v-0x800C9578 for v in struct.unpack_from("<II", overlay, 0x38))
        motion = disc.read(f"ANIM/HB_M1S{scene:02d}.ANM")
        reactions = {}
        for i in range(13):
            blend, active, state, first, last = struct.unpack_from("<BB3h", overlay, states+8*i)
            if state in (214, 215):
                pos = infos+16*(blend-76)
                src = struct.unpack_from("<I3Bxi2h", overlay, pos)
                dst = struct.unpack_from("<Bxxxi2h", overlay, pos+20)
                if (src != (0x80044CA4, blend, 0, active, 10*4096, -1, first) or
                        dst != (active, 18*4096, first, last) or last-first != 14 or
                        not 676 <= first < last < 831):
                    raise ValueError("unexpected Creeper foot reaction")
                reactions[state] = motion[(first-676)*156:(last+1-676)*156]
        if set(reactions) != {214, 215} or any(len(v) != 15*156 for v in reactions.values()):
            raise ValueError("incomplete Creeper reactions")
        feet = reactions[214] + reactions[215]
        samples = bytearray()
        tones = convert_tones(disc.read(f"SND/MEP1{scene:02d}.VAB"), notes, samples)
        header = struct.pack("<4sHHIHBBIHH", b"SHEF", 0, 0, 0, count, scene+3, 11, len(samples), 30, 0)
        result[name+".dat"] = header + rows + clips + keys + strike + feet + tones + samples + model
    return result
