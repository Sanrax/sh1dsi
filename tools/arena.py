"""Prepare the boiler descent and MAP1_S05 fire assets."""
import struct

from vab import decode_vag, sample_data, tone_rate, tone_row
from xa import stereo_xa


def loop_tone(disc, bank, note):
    vab = disc.read(bank)
    tone = tone_row(vab, 0, note)
    raw = sample_data(vab, struct.unpack_from("<H", vab, tone+22)[0])
    pcm = decode_vag(raw, looping=True)
    repeat, = (i*28 for i, flags in enumerate(raw[1:len(pcm)//56*16:16]) if flags & 4)
    if not 0 < 2*repeat < len(pcm):
        raise ValueError("invalid arena sound loop")
    volume = vab[tone+2]*vab[33]//127
    return struct.pack("<IHHB3x", len(pcm), repeat, tone_rate(vab, tone, note), volume) + pcm


def lift_data(disc):
    # MAP1_S02 state 106. Harry's layer starts at frame 676.
    source = disc.read("ANIM/HB_M1S02.ANM")
    frames = source[(960-676)*156:(1017-676)*156]
    if len(frames) != 57*156:
        raise ValueError("incomplete boiler descent animation")
    return frames + loop_tone(disc, "SND/MEP102.VAB", 36)


def damage_frames(overlay, harry, base=None, *, death_start=689):
    # s_MapOverlayHdr.harryMapAnimInfos and field_38 map player states to
    # local clips. MAP1_S00 and MAP1_S05 have different rates for the same keys.
    infos, states = (ptr-0x800C9578 for ptr in struct.unpack_from("<II", overlay, 0x38))
    sizes = {210: 15, 211: 15, 212: 13, 213: 13}
    if base is not None:
        sizes.update({247: 23, 248: 29})
        offset, _, _, stride = struct.unpack_from("<HBBH", base)
        if stride != 156:
            raise ValueError("unexpected HB_BASE stride")
        base = base[offset:]
    clips = {}
    for i in range(40):
        _, active, state, _, end = struct.unpack_from("<BB3h", overlay, states+8*i)
        if state not in sizes:
            continue
        status, rate, start, last = struct.unpack_from("<Bxxxi2h", overlay, infos+16*(active-76)+4)
        if (status != active or last != end or last-start+1 != sizes[state] or
                not 0 < rate <= 60*4096 or rate % 4096):
            raise ValueError("unexpected Harry reaction clip")
        if state >= 247:
            frames = base[start*156:(last+1)*156]
        else:
            frames = harry[(start-676)*156:(last+1-676)*156]
        if len(frames) != sizes[state]*156:
            raise ValueError("incomplete Harry reaction")
        clips[state] = rate//4096, frames
    death = harry[(death_start-676)*156:(death_start-676+36)*156]
    if len(death) != 36*156 or clips.keys() != sizes.keys():
        raise ValueError("missing Harry damage frames")
    return bytes(clips[key][0] for key in sizes) + death + b"".join(clips[key][1] for key in sizes)


def arena_data(disc):
    reaction = damage_frames(disc.read("VIN/MAP1_S05.BIN"), disc.read("ANIM/HB_M1S05.ANM"),
                             disc.read("ANIM/HB_BASE.ANM"))
    # SD_Call(4731), XA table entry 635. The stream's EOF is on sector 85.
    death = stereo_xa(disc.track, 0x16f07+5405, 85, 15, 5)
    return (loop_tone(disc, "SND/MAP105.VAB", 43) + reaction + death +
            loop_tone(disc, "SND/MAP105.VAB", 58))


def fire_texture(disc):
    tim = disc.read("TIM/FIRE.TIM")
    if (struct.unpack_from("<III4H", tim) != (16, 8, 76, 0, 0, 16, 2) or
            struct.unpack_from("<I4H", tim, 84) != (8716, 0, 0, 32, 136)):
        raise ValueError("unexpected arena fire texture")
    # Index 15 is transparent. Brighten the flame palette for the DSi's
    # alpha blend, since the PS1 adds overlapping flame texels together.
    clut = struct.unpack_from("<16H", tim, 20)
    if clut[-1] or any(color == 0 for color in clut[:-1]):
        raise ValueError("unexpected arena fire transparency")
    colors = []
    for color in reversed(clut):
        r, g, b = (color & 31), ((color >> 5) & 31), ((color >> 10) & 31)
        colors.append(min(31, r*3) | (min(31, g*2) << 5) | (min(31, b*2) << 10))
    return bytes(texel ^ 255 for texel in tim[96:96+8192]), struct.pack("<16H", *colors)
