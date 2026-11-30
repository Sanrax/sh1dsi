"""Convert the Orridge Bridge panel prompts and original MAP200 SPU cues."""
import struct

from arena import loop_tone
from pickup import prompt_data
from vab import convert_tones


def drawbridge_data(disc):
    prompts = b"".join(prompt_data(disc, n, choices=n == 44, map_bearings=True, old_town=True)
                       for n in (43, 44, 61))
    samples = bytearray()
    bank = "SND/MAP200.VAB"
    tones = convert_tones(disc.read(bank), ((0, 49, 64), (0, 53, 64), (0, 55, 127)), samples)
    return (struct.pack("<4sI", b"SHDP", len(samples)) + prompts + tones + samples +
            loop_tone(disc, bank, 50) + loop_tone(disc, bank, 54))
