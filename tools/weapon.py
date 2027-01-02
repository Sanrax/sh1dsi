"""Convert the original equipped weapon, hand, motion and sound bank."""

import struct

from vab import convert_tones, decode_vag, sample_data, tone_rate, tone_row


# Extra 64x32 tiles fit in the unused bottom quarter of the HERO texture.
# The adjacent CLUT rows follow the original 15 actor palettes.
EXTRA_TILES = {"PIPE": (0, 15, 1), "KATANA": (64, 16, 3), "HPRGUN": (128, 19, 1),
               "CSAW": (192, 20, 3), "DRILL": (256, 23, 3)}


def equipped_tiles(disc, pixels, cluts):
    pixels, cluts = bytearray(pixels), bytearray(cluts)
    for name, (u, palette, count) in EXTRA_TILES.items():
        tim = disc.read(f"ITEM/{name}.TIM")
        image = 20+32*count
        if (struct.unpack_from("<III4H", tim) != (16, 8, image-8, 0, 0, 16, count)
                or struct.unpack_from("<I4H", tim, image) != (1036, 0, 0, 16, 32)
                or len(cluts) != palette*32):
            raise ValueError(f"unexpected {name} texture")
        cluts.extend(tim[20:image])
        for y in range(32):
            start = (192+32*(u//256)+y)*128+(u%256)//2
            pixels[start:start+32] = tim[image+12+y*32:image+44+y*32]
    return pixels, cluts


def hand_mesh(model, name):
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
    batches = {}
    tile = EXTRA_TILES.get(name.decode())
    for i in range(faces):
        face = model[prim+20*i:prim+20*(i+1)]
        palette = int.from_bytes(face[2:4], "little") >> 6
        if face[7] or palette >= (tile[2] if tile else 15):
            raise ValueError(f"unexpected {name!r} material")
        corners = (0, 1, 2) if face[15] == 255 else (0, 1, 3, 2)
        output = batches.setdefault((palette+(tile[1] if tile else 0), len(corners)), bytearray())
        for corner in corners:
            vertex = face[12+corner]
            uv = (0, 4, 8, 10)[corner]
            u, v = face[uv:uv+2]
            if vertex >= vertices or v >= 192 or (tile and (u >= 64 or v >= 32)):
                raise ValueError(f"unexpected {name!r} vertex")
            output.extend(model[xy+4*vertex:xy+4*(vertex+1)])
            output.extend(model[z+2*vertex:z+2*(vertex+1)])
            output.extend((u+tile[0]%256, v+192+32*(tile[0]//256)) if tile else (u, v))
    return list(batches.items())


def weapon_data(disc, name, animation, last_frame, bank, notes, grip, profile, magic=b"SHW3"):
    # FS_BUFFER_12 begins at Harry keyframe 568.
    length = (last_frame-568+1)*156
    motion = disc.read(f"ANIM/HB_WEP{animation}.ANM")[:length]
    if len(motion) != length:
        raise ValueError(f"incomplete {name} animation")
    meshes = hand_mesh(disc.read("CHARA/HERO.ILM"), grip)
    meshes += hand_mesh(disc.read(f"ITEM/{name}.PLM"), name.encode("ascii"))
    if len(meshes) > 5 or sum(len(m) for _, m in meshes) > 384*8:
        raise ValueError(f"oversized {name} model")
    batches = b"".join(struct.pack("<HBB", len(m)//8, row, primitive) for (row, primitive), m in meshes)
    samples = bytearray()
    vab = disc.read(f"SND/{bank}.VAB")
    if magic == b"SHP2":
        tones = bytearray()
        repeats = [0, 0, 0]
        for i, note in enumerate(notes):
            row = tone_row(vab, 0, note)
            data = sample_data(vab, struct.unpack_from("<H", vab, row+22)[0])
            pcm = decode_vag(data, looping=True)
            # libnds expects the repeat offset in 32-bit words.
            starts = [j//16*14 for j in range(0, len(data), 16) if data[j+1] & 4]
            if len(starts) != 1 or not 0 < starts[0]*4 < len(pcm):
                raise ValueError(f"unexpected {bank} loop")
            repeats[i] = starts[0]
            volume = vab[row+2]*vab[33]//127
            tones.extend(struct.pack("<IIHBB", len(samples), len(pcm), tone_rate(vab, row, note),
                                     volume, vab[row+3]))
            samples.extend(pcm)
        profile.extend(struct.pack("<3H2x", *repeats))
    else:
        tones = convert_tones(vab, notes, samples)
    return (struct.pack("<4sIHBB", magic, len(samples), last_frame, len(meshes), len(notes)) +
            batches.ljust(20, b"\0") + profile + motion + b"".join(m for _, m in meshes) + tones + samples)


def motion_clips(body, info, indices):
    # HARRY_WEAPON_ANIM_INFOS pairs a transition with each playing clip.
    clips = bytearray()
    last = 0
    for i in indices:
        address = 0x80028B94-0x80024B60+16*(info+2*i+1)
        rate, start, end = struct.unpack_from("<iHH", body, address+8)
        if rate % 4096 or not 568 <= start <= end or not 0 < abs(rate) <= 60*4096:
            raise ValueError(f"unexpected animation at weapon entry {info}, clip {i}")
        clips.extend(struct.pack("<HHh", start, end, rate//4096))
        last = max(last, end)
    return clips, last


def firearm_data(disc, body):
    # Player_WeaponUpdate, g_Items_WeaponAttackInfos and the original VAB names.
    models = (("HANDGUN", 4, 78, 32, "PISTOL"), ("RIFLE", 51, 96, 33, "RIFEL"),
              ("SHOTGUN", 52, 114, 34, "SHOTGUN"), ("HPRGUN", 53, 132, 35, "HYPER"))
    notes = ((0, 48, 64), (0, 49, 64), (0, 50, 64))
    result = {}
    for name, animation, info, attack, bank in models:
        # Player_UpperBodyUpdate also uses Unk32 to raise with a lock and
        # Unk29 to change target. The rifle enters Unk29 even without a lock.
        rifle = name == "RIFLE"
        profile, last = motion_clips(body, info, (1 if rifle else 0, 8, 2, 6, 3, 5, 4, 1))
        address = 0x800AD4C8-0x80024B60+24*attack
        distance, minimum, damage, interval, maximum, rays, error, ring = struct.unpack_from(
            "<4H4B", body, address)
        if minimum or interval or maximum or body[address+16] != 3:
            raise ValueError(f"unexpected {name} attack record")
        profile.extend(struct.pack("<HH4B", distance, damage, rays, error, ring, body[address+18]))
        # Combat_HitApply uses the Q4.12 shock at s_AttackInfo + 0xC.
        profile.extend(body[address+12:address+14] + bytes(2))
        grip = b"10RHAND4" if rifle else b"10RHAND3"
        # SFX 1299 uses program 0 note 48 at 0.19 volume and has no reload or dry cues.
        sounds = ((0, 48, 24),) if name == "HPRGUN" else notes
        result[name.lower()+".dat"] = weapon_data(disc, name, animation, last, bank, sounds,
                                                   grip, profile, b"SHF4")
    return result


def melee_data(disc, body):
    # Player_WeaponUpdate selects HB_WEP and a block of HARRY_WEAPON_ANIM_INFOS.
    # g_Player_EquippedWeaponInfos uses FUEL.VAB for SFX 1293-1295 and 1298.
    models = (("KNIFE", 3, 30, 0, 48), ("PIPE", 2, 20, 1, 49), ("HAMMER", 2, 10, 4, 49),
              ("KATANA", 9, 40, 6, 53), ("AXE", 1, 0, 7, 50),
              ("CSAW", 6, 50, 5, None), ("DRILL", 8, 64, 2, None))
    result = {}
    for name, animation, info, attack, note in models:
        profile, last = motion_clips(body, info, range(5))
        # Original tap, hold and multitap records, including shock, without sound or pointer fields.
        for mode in range(3):
            address = 0x800AD4C8-0x80024B60+24*(attack+10*mode)
            profile.extend(body[address:address+17])
            profile.append(body[address+18])
        bank, notes, magic = "FUEL", [(0, note, 64)], b"SHW3"
        if note is None:
            # Two more clips for warm raises and the powered ready loop.
            extra, last = motion_clips(body, info, (5, 6))
            profile.extend(extra)
            bank = "SAW" if name == "CSAW" else "DRILL"
            notes = (48, 49) if bank == "SAW" else (48, 49, 50)
            magic = b"SHP2"
        result[name.lower()+".dat"] = weapon_data(disc, name, animation, last, bank, notes,
                                                   b"10RHAND2", profile, magic)
    return result
