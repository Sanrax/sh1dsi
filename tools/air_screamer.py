# SPDX-License-Identifier: GPL-3.0-only
# MAP2_S00 sharedData_800CAA98_0_s01 and AirScreamer_Update.
# Copyright (C) 2026 shdecompilations
"""Convert the outdoor Air Screamer motion, detection and contact tables."""
import struct

from scene_model import ordered_rig

BASE = 0x800C9578
DATA = 0x800CA908


def motion_rate(mode, value):
    if mode == 0 and 0 < value <= 60*4096:
        return value
    # MAP2_S00 relocations of sharedFunc_800D7714 and sharedFunc_800D77D0.
    if mode == 1 and value in (0x800E1EAC, 0x800E1F68):
        return -1 if value == 0x800E1EAC else -2
    raise ValueError("unexpected Air Screamer motion callback")


def tracks(overlay, animation):
    start = DATA-BASE
    data = overlay[start:start+0xD84]
    result = bytearray()
    # Pair zero has -1 key indices. Only the other 27 pairs address BIRD.ANM.
    for clip in range(1, 28):
        blend, status, mode, target, speed, source, dest = struct.unpack_from("<I3BxI2h", data, 32*clip)
        play, active, flags, link, value, first, last = struct.unpack_from("<I3BxI2h", data, 32*clip+16)
        loop = play == 0x80044B38
        if (blend != 0x80044CA4 or status != 2*clip or target != status+1 or source != -1 or
                dest != first or active != target or play not in (0x80044B38, 0x800449F0) or
                not 0 <= first < last < 524 or (link != 255 if loop else link not in range(2, 56, 2))):
            raise ValueError(f"invalid Air Screamer animation {clip}")
        result.extend(struct.pack("<ii4H", motion_rate(mode, speed), motion_rate(flags, value),
                                  first, last, 0 if loop else link//2, 0))

    # The decomp's field_380[39][keyframeIdx] addresses the remaining
    # 262 pairs as a flat array. Each frame consumes only eight flag bits.
    result.extend(data[0x380:0x4B8])
    result.extend(bytes(struct.unpack_from("<524I", data, 0x4B8)))
    for index, (sound, volume) in enumerate(struct.iter_unpack("<HH", data[0xCE8:0xD14])):
        if sound != (1313, 1316, *range(1376, 1384), 1316)[index] or volume > 255:
            raise ValueError("invalid Air Screamer sound")
        result.append(volume)
    result.append(0)
    if max(data[0xD3C:0xD48]) > 2:
        raise ValueError("invalid Air Screamer target index")
    result.extend(data[0xD14:0xD48])
    result.extend(data[0xD5C:])

    # Relocate the five terminated SVECTOR lists to parent-first rig order.
    _, order = ordered_rig(animation[20:122])
    if tuple(order[i] for i in (1, 9, 10, 2)) != (1, 2, 3, 10):
        raise ValueError("unexpected Air Screamer bend hierarchy")
    scales = struct.unpack_from("<3i4x3i", overlay, 0x800EEAF4-BASE)
    if scales != (4608,)*3 + (3584,)*3:
        raise ValueError("unexpected Air Screamer body scales")
    offset = 0x800CA860
    for address, count in zip(struct.unpack_from("<5I", data, 0xD48), (1, 2, 2, 2, 9)):
        if address != offset:
            raise ValueError("unexpected Air Screamer attachment address")
        for i in range(count+1):
            x, y, z, bone = struct.unpack_from("<4h", overlay, offset-BASE)
            offset += 8
            if i == count:
                if bone != -1:
                    raise ValueError("missing attachment terminator")
            elif bone in order:
                result.extend(struct.pack("<3hH", x, y, z, order[bone]))
            else:
                raise ValueError("invalid Air Screamer bone")
    if offset != DATA:
        raise ValueError("incomplete Air Screamer rig")
    # sharedFunc_800E021C_2_s00 selects speed by bearing and control state.
    glide = overlay[0x800EEAC4-BASE:0x800EEAF4-BASE]
    if len(glide) != 48 or any(v not in (8, 9, 10) for v in glide):
        raise ValueError("unexpected Air Screamer glide profile")
    result.extend(glide)
    return result


def town_bird(disc, body):
    from enemy import bird_model, town_spawns
    from old_town import collision_ceilings
    from vab import convert_tones

    overlay = disc.read("VIN/MAP2_S00.BIN")
    motion = tracks(overlay, disc.read("ANIM/BIRD.ANM"))
    # g_Items_WeaponAttackInfos[40..42], in clip order. Windows are
    # relative to the start key, as in Combat_AttackStartKeyframeGet.
    strikes = bytearray()
    for i, window in enumerate(((2, 7), (2, 7), (10, 8))):
        offset = 0x800AD4C8-0x80024B60+24*(40+i)
        first, span, kind = struct.unpack_from("<3B", body, offset+14)
        start, end = struct.unpack_from("<HH", motion, 16*i+8)
        if (first, span) != window or kind != 2 or start+first+span > end:
            raise ValueError("invalid Air Screamer strike")
        strikes.extend(body[offset:offset+16])

    # sharedFunc_800D2274 reads g_Vab_InfoTable. Index 10 repeats
    # index 1 with a different level. sharedFunc_800D2364 adds the splash.
    samples = bytearray()
    tones = bytearray()
    for bank, path, effects in ((0, "1ST/BASE.VAB", (1313, 1316)),
                                (2, "SND/MAP200.VAB", (*range(1376, 1384), 1590))):
        notes = []
        for effect in effects:
            offset = 0x800ACAA8-0x80024B60+6*(effect-1280)
            _, program, source, note, attenuation = struct.unpack_from("<HBBBb", body, offset)
            if source != bank or not -127 < attenuation <= 0:
                raise ValueError("invalid Air Screamer sound bank")
            notes.append((program, note, 127+attenuation))
        tones.extend(convert_tones(disc.read(path), notes, samples))
    header = struct.pack("<4sHHIHBBIHH", b"SHEG", 0, 0, 0, 3, 10, 2, len(samples), 0, 0)
    return (header + town_spawns(overlay, 2) + collision_ceilings(overlay) + motion +
            strikes + tones + samples + bird_model(disc))
