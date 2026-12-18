"""MAP0_S01 Cafe conversation from the USA 1.1 overlay and CAFE.DMS."""
import struct

from dms import transforms
from pickup import prompt_data
from scene_model import scene_model
from xa import map_dialogue


def cafe_assets(disc, body):
    cuts = [(0, 27), (27, 22), (49, 91), (140, 1), (141, 19), (160, 14),
            (174, 11), (185, 10), (195, 12), (207, 16), (223, 29), (252, 29),
            (281, 16), (297, 1), (298, 11)]
    origin, frames = transforms(disc, "ANIM/CAFE.DMS", (b"HERO", b"SIBY"), cuts, local=True)
    track = b"".join(struct.pack("<15h", *camera, *hero, *cybil) for camera, hero, cybil in frames)
    motion = disc.read("ANIM/HB_M0S01.ANM")[(827-676)*156:(1085-676)*156]
    if len(motion) != 258*156:
        raise ValueError("missing Cafe motions")

    def hands(index, _):
        # Bare left, armed left, bare right and armed right.
        return {18: 16, 19: 32, 20: 64, 21: 128}.get(index, 0)

    actor = scene_model(disc, "SIBYL", "SBL", b"SHCY", 404, hands)
    overlay = disc.read("VIN/MAP0_S01.BIN")
    commands = struct.unpack_from("<44H", overlay, 0x800de0cc-0x800c9578)
    if commands[-1] or not all(commands[:-1]):
        raise ValueError("unexpected Cafe dialogue table")
    # Message 43 uses Event_DisplayMapMsg, so it consumes no XA command.
    pages = [prompt_data(disc, n, map_name="MAP0_S01", choices=False, map_bearings=True, subtitle=True)
             for n in range(15, 59)]
    return {"cybil.dat": struct.pack("<4s3i", b"SHCF", *origin) + track + motion + actor,
            "cybiltext.dat": map_dialogue(disc, body, pages, commands[:-1])}
