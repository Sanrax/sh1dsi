"""MAP0_S01 Cafe conversation from the USA 1.1 overlay and CAFE.DMS."""
import struct

from dms import transforms
from pickup import prompt_data
from scene_model import scene_model
from xa import dialogue, map_dialogue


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
    from room import field_messages
    alert, radio, dream = struct.unpack_from("<3H", overlay, 0x800de124-0x800c9578)
    def captions(*ids):
        return [prompt_data(disc, n, choices=False, map_bearings=True, subtitle=True,
                            map_name="MAP0_S01") for n in ids]

    # MAP2_S00 MapEvent_CutsceneExitCafe displays a silent map message.
    question = prompt_data(disc, 16, choices=False, map_bearings=True, subtitle=True, old_town=True)
    return {"cafeexit.dat": dialogue(disc, [question], []),
            "radioalert.dat": map_dialogue(disc, body, captions(62, 63), [alert, radio]),
            "dream.dat": map_dialogue(disc, body, captions(68), [dream]),
            "cafenotices.dat": field_messages(disc, "MAP0_S01", (7, 8, 9, *range(14, 17), *range(18, 22))),
            "cybil.dat": struct.pack("<4s3i", b"SHCF", *origin) + track + motion + actor,
            "cybiltext.dat": map_dialogue(disc, body, pages, commands[:-1])}


def cafe_pickups(disc):
    """Keep MAP_EVENTS order, including the flashlight and map at the same counter."""
    from room_format import LIMITS
    from pickup import model_corners, pickup_entries, tim00_tile

    name = "MAP0_S01"
    # Event, inspection model, TMD counts, CLUT, message and paperMapIdx.
    items = (
        (0, 0x21, (64, 66, 124), 1, 6, 0),
        (1, 0x21, (64, 66, 124), 1, 6, 0),
        (10, 0x80, (41, 47, 74), 4, 60, 0),
        (11, 0xe0, (89, 80, 178), 11, 61, 0),
        (12, 0, None, 0, 59, 1),
        (13, 0xe1, (36, 47, 64), 15, 64, 0),
    )
    entries, models = [], {}
    for index, model, counts, clut, message, page in items:
        # Health drinks use UNQ21 for inspection and item 32 in inventory.
        reward = 32 if model == 0x21 else model
        if model not in models:
            tile = corners = b""
            if model:
                u, v = (clut//4)*64, (clut%4)*64
                pixels, palette = tim00_tile(disc, u, v, clut)
                tile = pixels + palette
                corners = model_corners(disc.read(f"ITEM/UNQ{model:02X}.TMD"), counts,
                                        (11+64*clut, 15), v, v, u_offset=u)
            prompt = prompt_data(disc, message, map_name=name, map_bearings=True)
            models[model] = struct.pack("<H", len(corners)//12) + tile + corners + prompt
        entries.append((index, reward, 1, list(models).index(model), 0, page))
    if sum(bool(model) for model in models) > LIMITS["PickupTileLimit"]:
        raise ValueError(f"{name} exceeds item texture slots")
    return pickup_entries(disc, name, entries, len(models)) + b"".join(models.values())


def cafe_window(disc):
    origin, frames = transforms(disc, "ANIM/CAFE2.DMS", (b"HERO", b"BIRD"), [(0, 155)], local=True)
    track = b"".join(struct.pack("<15h", *camera, *hero, *bird) for camera, hero, bird in frames)
    motion = disc.read("ANIM/HB_M0S01.ANM")[(948-676)*156:(1055-676)*156]
    if len(motion) != 107*156:
        raise ValueError("incomplete Cafe window motions")
    return struct.pack("<4s3i", b"SHCW", *origin) + track + motion
