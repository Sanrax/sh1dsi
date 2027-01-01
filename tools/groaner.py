# SPDX-License-Identifier: GPL-3.0-only
# MAP2_S00 Groaner_CollisionUpdate and GROANER_ANIM_INFOS.
# Copyright (C) 2026 shdecompilations
"""Pack the Groaner animation states and their two collision keys per frame."""
import struct

from arena import damage_frames
from enemy import town_spawns
from scene_model import animated_model
from vab import convert_tones, tone_rate, tone_row

BASE = 0x800C9578
KEYS = 0x800EEE54
FRAMES = 397


def shape_pair(clip, frame):
    """Preserve both indices. Repeated keys and loop wraps differ between tracks."""
    if clip in (1, 21):
        return 0x800F0268, frame, frame+1
    if clip == 2:
        f = frame-16
        return 0x800EF368, f-(f > 0)-(f >= 10), f-(f >= 9)-(f >= 19)
    if clip == 3:
        f = frame-37
        return 0x800EF7B4, f-2-(f >= 17)-(f >= 38), f-1-(f >= 16)-(f >= 37)-(f >= 39)
    if clip == 4:
        f = frame-78
        a = min(f-(f > 0), 5) if f < 9 else f-4
        b = min(f, 5) if f < 8 else f-3
        return 0x800EFF48, a, 0 if f == 15 else b
    if clip in (5, 22):
        f = frame-94
        return 0x800F03A8, f-(f >= 13)-(f >= 15), f+1-(f >= 12)-(f >= 14)-(f >= 15)
    if clip == 6:
        f = frame-111
        return 0x800EF4D0, f-(f > 0)-(f >= 11), f-(f >= 10)
    if clip == 7:
        f = frame-131
        return 0x800EFA84, f-3-(f >= 31), f-2-(f >= 30)
    if clip == 8:
        f = frame-165
        if f < 6:
            a = min(1, f//2)
        elif f < 10:
            a = min(4, f-4)
        else:
            a = 5 if f < 18 else min(8, f//2-3)
        if f < 5:
            b = min(1, f)
        elif f < 17:
            b = min(5, f-3-(f > 7))
        else:
            b = 0 if f == 25 else min(8, (f-1)//2-2)
        return 0x800F0038, a, b
    if clip == 9:
        f = frame-191
        return 0x800EF250, (f >= 5)+(f >= 12), (f >= 4)+(f >= 11)-2*(f == 15)
    if clip == 10:
        return 0x800EEE54, frame-214, frame-213
    if clip in (11, 23):
        f = frame-244
        a = f-(f > 0)-(f >= 9) if f < 12 else f//2+4-(f >= 16)
        b = f-(f >= 8) if f < 12 else (f-1)//2+5-(f >= 15)
        return 0x800F04C0, a, b
    if clip == 12:
        f = frame-265
        return 0x800EF638, f-(f >= 9), f+1-(f >= 8)
    if clip == 13:
        f = frame-285
        return 0x800EFCDC, f-(f > 0)-(f >= 31), f-(f >= 30)-(f >= 32)
    if clip == 14:
        f = frame-319
        if f < 7:
            a = f//2
        elif f < 16:
            a = min(8, f-3-(f > 9))
        else:
            a = f-7-(f >= 20)
        if f < 9:
            b = f-(f >= 2)-(f >= 4)
        elif f < 15:
            b = min(8, f-5)
        else:
            b = 0 if f == 26 else f-6-(f >= 19)
        return 0x800F00EC, a, b
    if clip == 15:
        f = frame-346
        return 0x800EF0AC, f-(f >= 3)-(f >= 9)-(f >= 12)-(f >= 13), f+1-(f >= 2)-(f >= 8)-(f >= 11)-(f >= 12)
    if clip == 16:
        return 0x800EF1B0, frame-363, (frame-362) & 7
    if clip == 17:
        f = frame-371
        if f < 12:
            a = min(f, 3) if f < 9 else 4
        else:
            a = min(f//2-1, 7) if f < 22 else f-14-(f >= 24)
        if f < 11:
            b = min(f+1, 3) if f < 8 else 4
        else:
            b = min((f-1)//2, 7) if f < 21 else f-13-(f >= 23)
        return 0x800EF28C, a, 0 if f == 25 else b
    if clip in (18, 19, 20):
        return ((0x800F0268, 15, 15), (0x800F03A8, 13, 13), (0x800F04C0, 13, 13))[clip-18]
    raise ValueError("unknown Groaner clip")


def key_index(address):
    index, remainder = divmod(address-KEYS, 20)
    if remainder or not 0 <= index < 301:
        raise ValueError("invalid Groaner collision address")
    return index


def blend_pairs(clip, first):
    # Inactive ANIM_STATUS selects shapes by relKeyframeIdx_100, not
    # the nearest pose. A recoil ending in idle can retain the old shape.
    if clip == 9:
        recoil = {5: 0x800EF4BC, 13: 0x800EF624, 25: 0x800EF7A0}
        return [(key_index(recoil[i]), first) if i in recoil else (65535, 65535) for i in range(26)]
    if clip == 17:
        idle = key_index(0x800EF250)
        return [(idle+(i >= 5)+(i >= 12), first) for i in range(100)] + [(first, first)]
    if clip == 10:
        return [(key_index(0x800EF19C), first)]
    for death, recoil, stun, begin, end in ((1, 21, 4, 78, 93), (5, 22, 8, 165, 190),
                                           (11, 23, 14, 319, 345)):
        if clip in (death, recoil):
            rows = (shape_pair(stun, frame) for frame in range(begin, end+1))
            return [(key_index(base)+a, first) for base, a, _ in rows]
    # The left knockdown blend uses the base key, two frames before
    # the first active left-flank knockdown key.
    if clip == 13:
        first = key_index(0x800EFCDC)
    return [(first, first)]


def tracks(overlay):
    # sym.map2_s00.txt. The 301 contiguous s_CharaKeyframe records end
    # at MAP_ROOM_IDXS. PlayOnce links before collision at the final key.
    keys = overlay[KEYS-BASE:0x800F05D8-BASE]
    if len(keys) != 301*20:
        raise ValueError("incomplete Groaner collision data")
    clips = bytearray()
    pairs = [(0, 0)]*FRAMES
    for clip in range(1, 24):
        pos = 0x800EEB14-BASE + clip*32
        blend, status, flags, target, speed, source, dest = struct.unpack_from("<I3Bxi2h", overlay, pos)
        play, active, mode, link, rate, start, end = struct.unpack_from("<I3Bxi2h", overlay, pos+16)
        loop = play == 0x80044B38
        if (blend != 0x80044CA4 or status != 2*clip or flags or target != status+1 or source != -1 or
                not 0 < speed <= 32*4096 or dest != start or active != target or mode or
                play not in (0x80044B38, 0x800449F0) or not 0 <= rate <= 60*4096 or
                not 0 <= start < end < FRAMES or (link != 255 if loop else link not in range(2, 48, 2))):
            raise ValueError(f"unexpected Groaner animation {clip}")
        base, a, _ = shape_pair(clip, start)
        blends = blend_pairs(clip, key_index(base)+a)
        clips.extend(struct.pack("<ii6H", speed, rate, start, end, 0 if loop else link//2, 0, len(pairs), len(blends)))
        pairs.extend(blends)
        for frame in range(start, end+loop):
            base, a, b = shape_pair(clip, frame)
            offset = key_index(base)
            pair = offset+a, offset+b
            if min(pair) < 0 or max(pair) >= len(keys)//20 or pairs[frame] not in ((0, 0), pair):
                raise ValueError(f"invalid Groaner collision at {frame}")
            pairs[frame] = pair
    return clips + keys + b"".join(struct.pack("<HH", *p) for p in pairs)


def footstep_rates(vab, program, note, _):
    # Sd_SfxWithPitchPlay, with C division toward zero for signed pitches.
    row = tone_row(vab, program, note)
    rates = []
    for value in range(256):
        pitch = (value if value < 128 else value-256)*5
        key = note + int(pitch/127)
        fine = pitch % 127 if pitch > 0 else 127-abs(pitch) % 127
        if tone_row(vab, program, key) != row:
            raise ValueError("Groaner pitch changes the footstep sample")
        rates.append(tone_rate(vab, row, key+fine/128))
    return struct.pack("<256H", *rates)


def groaner(disc, body):
    # chara_file_infos.c and MAP2_S00 sharedFunc_800E71E8_2_s00.
    # g_Vab_InfoTable is indexed from Sfx_Base (1280).
    overlay = disc.read("VIN/MAP2_S00.BIN")
    notes = []
    for effect in (1406, 1409, 1410, 1411, 1413, 1414):
        offset = 0x800ACAA8-0x80024B60+6*(effect-1280)
        _, program, bank, note, minimum = struct.unpack_from("<HBBBb", body, offset)
        if bank != 2 or program != 3 or not -127 < minimum <= 0:
            raise ValueError("unexpected Groaner voice bank")
        notes.append((program, note, 127+minimum))
    samples = bytearray()
    vab = disc.read("SND/MAP200.VAB")
    tones = convert_tones(vab, notes, samples)
    rates = footstep_rates(vab, *notes[4])
    # g_Items_WeaponAttackInfos[AttackType_Groaner]. JumpAttack starts at key 214.
    pos = 0x800AD4C8-0x80024B60+24*43
    if body[pos+14:pos+17] != bytes((8, 2, 2)):
        raise ValueError("unexpected Groaner strike window")
    strike = body[pos:pos+14]
    # MAP2_S00 state 202, active slot 81. The room shares Harry's reactions.
    infos, states = (v-BASE for v in struct.unpack_from("<II", overlay, 0x38))
    if (struct.unpack_from("<Bh", overlay, states+2*8+1) != (81, 202) or
            struct.unpack_from("<2h", overlay, infos+16*(81-76)+12) != (689, 724)):
        raise ValueError("unexpected Old Town death clip")
    damage = damage_frames(overlay, disc.read("ANIM/HB_M2S00.ANM"), death_start=689)
    model = animated_model(disc, "DOG", "DOG", "DOG", b"SHDG", FRAMES, lambda *_: 0, 23, 1, 0, 128, 5)
    header = struct.pack("<4sHHIHBBIHH", b"SHEG", 0, 0, 0, 3, 10, 4, len(samples), 301, 0)
    # sharedData_800EEE3C_2_s00 precedes the first collision key.
    sight = overlay[0x800EEE3C-BASE:KEYS-BASE]
    for base, step in struct.iter_unpack("<ii", sight):
        if not 0 < base <= base+step <= 40*4096:
            raise ValueError("invalid Groaner sight range")
    return (header + town_spawns(overlay, 4) + damage + tracks(overlay) + sight +
            strike + rates + tones + samples + model)
