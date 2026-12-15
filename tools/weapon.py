"""Convert the original equipped weapon, hand, motion and sound bank."""

import struct

from vab import convert_tones


# Two 64x32 tiles fit in the unused bottom quarter of the HERO texture.
# The adjacent CLUT rows follow the original 15 actor palettes.
EXTRA_TILES = {"PIPE": (0, 15, 1), "KATANA": (64, 16, 3)}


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
            start = (192+y)*128+u//2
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
            output.extend((u+tile[0], v+192) if tile else (u, v))
    return list(batches.items())


def weapon_data(disc, name, animation, last_frame, bank, notes, grip, profile=b""):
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
    tones = convert_tones(disc.read(f"SND/{bank}.VAB"), notes, samples)
    return (struct.pack("<4sIHBB", b"SHW2", len(samples), last_frame, len(meshes), len(notes)) +
            batches.ljust(20, b"\0") + profile + motion + b"".join(m for _, m in meshes) + tones + samples)


def melee_data(disc, body):
    # Player_WeaponUpdate selects HB_WEP and a block of HARRY_WEAPON_ANIM_INFOS.
    # g_Player_EquippedWeaponInfos uses FUEL.VAB for SFX 1293-1295 and 1298.
    models = (("KNIFE", 3, 30, 0, 48), ("PIPE", 2, 20, 1, 49), ("HAMMER", 2, 10, 4, 49),
              ("KATANA", 9, 40, 6, 53), ("AXE", 1, 0, 7, 50))
    result = {}
    for name, animation, info, attack, note in models:
        profile = bytearray()
        last = 0
        for i in range(5):
            address = 0x80028B94-0x80024B60+16*(info+2*i+1)
            rate, start, end = struct.unpack_from("<iHH", body, address+8)
            if rate % 4096 or not 568 <= start < end:
                raise ValueError(f"unexpected {name} clip")
            profile.extend(struct.pack("<HHh", start, end, rate//4096))
            last = max(last, end)
        # Original tap, hold and multitap records, without shock, sound or pointer fields.
        for mode in range(3):
            address = 0x800AD4C8-0x80024B60+24*(attack+10*mode)
            profile.extend(body[address:address+12])
            profile.extend(body[address+14:address+17])
            profile.append(body[address+18])
        result[name.lower()+".dat"] = weapon_data(disc, name, animation, last, "FUEL",
                                                   [(0, note, 64)], b"10RHAND2", profile+bytes(2))
    return result
