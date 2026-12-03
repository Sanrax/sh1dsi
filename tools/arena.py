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


def damage_frames(source):
    # Common map-specific death and directional damage frames.
    clips = ((689, 724), (729, 743), (748, 762), (769, 781), (788, 800))
    reaction = b"".join(source[(a-676)*156:(b+1-676)*156] for a,b in clips)
    if len(reaction) != 92*156:
        raise ValueError("incomplete damage animation")
    return reaction


def arena_data(disc):
    reaction = damage_frames(disc.read("ANIM/HB_M1S05.ANM"))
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
