"""Convert the MAP1_S02 boiler menu and its original SPU effects."""
import struct

from pickup import prompt_data
from vab import convert_tones, decode_vag, sample_data, tone_rate, tone_row


def boiler_gate_data(disc):
    options = bytearray()
    for i, message in enumerate((42, 43, 44)):
        text = prompt_data(disc, message, choices=False, map_bearings=True, otherworld=True)
        glyphs = range(36, len(text), 158)
        left = min(text[g] for g in glyphs)
        for g in glyphs:
            text[g] += 25 - left
            text[g+1] = (96+16*i)*4//5
        options.extend(text)

    vab = disc.read("SND/MEP102.VAB")
    samples = bytearray()
    # Sfx 1452 starts the valve. Effect 1453 loops during the door movement.
    tones = convert_tones(vab, [(0, 37, 64)], samples)
    tone = tone_row(vab, 0, 38)
    raw = sample_data(vab, struct.unpack_from("<H", vab, tone+22)[0])
    loop = decode_vag(raw, looping=True)
    repeat, = (i*28 for i, flags in enumerate(raw[1:len(loop)//56*16:16]) if flags & 4)
    if not 0 < 2*repeat < len(loop):
        raise ValueError("unexpected boiler gate loop")
    volume = vab[tone+2]*vab[33]//127
    tones.extend(struct.pack("<IIHBB", len(samples), len(loop), tone_rate(vab, tone, 38), volume, vab[tone+3]))
    samples.extend(loop)
    return struct.pack("<4sIH2x", b"SHBG", len(samples), repeat) + options + tones + samples
