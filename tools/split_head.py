"""Extract Split Head's rig, both head meshes, animation and sounds."""
import struct

from harry import mesh_geometry
from vab import convert_tones, decode_vag, sample_data, tone_rate, tone_row


def split_head_data(disc):
    model = disc.read("CHARA/FAT.ILM")
    if struct.unpack_from("<I", model, 8)[0] != 35:
        raise ValueError("unexpected Split Head meshes")

    def head_variant(index, _):
        # WorldGfx_SplitHeadMeshSwap selects models 17–25 for the open head.
        if index < 17:
            return 0
        return 128 if index < 26 else 64

    vertices, groups = mesh_geometry(model, head_variant, 4)
    anm = disc.read("ANIM/FAT.ANM")
    offset, rotations, translations, stride, bones, _, active, _, frames, scale, root_y = struct.unpack_from(
        "<HBBHBBIIHBB", anm)
    if (rotations, translations, stride, bones, active, frames, scale, root_y) != (25, 3, 234, 25, 0xffffffff, 202, 2, 0):
        raise ValueError("unexpected Split Head animation")
    motion = anm[offset:offset+frames*stride]
    if len(motion) != frames*stride:
        raise ValueError("incomplete Split Head animation")

    tim = disc.read("CHARA/FAT.TIM")
    if (struct.unpack_from("<III4H", tim) != (16, 8, 140, 0, 0, 16, 4) or
            struct.unpack_from("<I4H", tim, 148) != (8204, 0, 0, 32, 128)):
        raise ValueError("unexpected Split Head skin")
    palettes = list(struct.iter_unpack("<16H", tim[20:148]))
    if any(0 in clut for clut in palettes):
        raise ValueError("unexpected Split Head skin transparency")

    samples = bytearray()
    # MAP1_S05 effects 1472, 1471, 1477, 1475 and 1479 in the ambient bank.
    # The footstep uses the rate measured in the PS1 replay.
    bank = disc.read("SND/MAP105.VAB")
    tones = convert_tones(bank,
                          ((0, 38, 64), (0, 36, 64), (0, 42, 64),
                           (0, 40, 64), (0, 44, 64)), samples)
    # 1473 is a looping SPU sample. Play the authored lead and loop once on a bite.
    tone = tone_row(bank, 0, 37)
    raw = sample_data(bank, struct.unpack_from("<H", bank, tone+22)[0])
    bite = decode_vag(raw, looping=True)
    tones += struct.pack("<IIHBB", len(samples), len(bite), tone_rate(bank,tone,37),
                         bank[tone+2]*bank[33]//127, bank[tone+3])
    samples.extend(bite)
    tones += convert_tones(disc.read("1ST/BASE.VAB"), ((1, 58, 16),), samples)
    data = bytearray(struct.pack("<4sHHII", b"SHB3", len(vertices), len(groups),
                                 sum(len(g)//4 for g in groups.values()), len(samples)))
    data.extend(anm[20:20+6*bones])
    data.extend(motion)
    for vertex in vertices:
        data.extend(struct.pack("<3hH", *vertex))
    for (palette, sides), stream in sorted(groups.items()):
        data.extend(struct.pack("<BBH", palette, sides, len(stream)//4))
        data.extend(stream)
    return data + tim[20:148] + tim[160:160+8192] + tones + samples
