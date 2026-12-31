"""Convert the USA MAP0_S00 approach to the alley."""
from itertools import pairwise
import struct

from dms import transforms
from movie import movie_data
from old_town import old_town
from pickup import prompt_data
from room import map_point_tables
from scene_model import scene_model
from xa import dialogue, map_dialogue


def cheryl_dialogue(disc, body, overlay):
    # MAP0_S00 g_Cutscene_MapMsgAudioCmds, followed through gSDXATable to the XA end markers.
    commands = struct.unpack_from("<3H", overlay, 0x800dfabc-0x800c9578)
    if commands != (0x100d, 0x1023, 0x1024):
        raise ValueError("unexpected Cheryl voice commands")
    pages = [prompt_data(disc, i, choices=False, map_bearings=True, subtitle=True, map_name="MAP0_S00")
             for i in (21, 22, 23)]
    return map_dialogue(disc, body, pages, commands)


def nightmare_dialogue(disc, body, overlay):
    commands = struct.unpack_from("<2H", overlay, 0x800dfac8-0x800c9578)
    if commands != (0x101e, 0x1017):
        raise ValueError("unexpected nightmare voice commands")
    pages = [prompt_data(disc, i, choices=False, map_bearings=True, subtitle=True, map_name="MAP0_S00")
             for i in (27, 28)]
    return map_dialogue(disc, body, pages, commands)


def rain_texture(disc, indexed_tim):
    # USA Particle_RainDraw on page 44 uses CLUT 0x1a30 and depth
    # variants. These palettes are embedded in the BG_ETC image itself.
    _, pixels, stride, height = indexed_tim(disc.read("TIM/BG_ETC.TIM"), 0)
    if (stride, height) != (64, 256):
        raise ValueError("unexpected rain image dimensions")
    palettes = bytearray()
    for row in range(104, 112):
        colors = struct.unpack_from("<16H", pixels, row*stride)
        if colors[-1] or not all(c & 32768 for c in colors[:-1]):
            raise ValueError("unexpected rain transparency")
        # The PS1 gradient ends at transparent index 15. DSi uses zero.
        palettes.extend(struct.pack("<16H", *reversed(colors)))
    atlas = bytes(pair ^ 255 for y in range(112, 128) for pair in pixels[y*stride:y*stride+16])
    return palettes + atlas


def insect_data(disc, overlay, indexed_tim):
    # USA MAP0_S00 func_800CBFB0 passes four VECTOR3s to func_800D0394.
    start = 0x800ca79c - 0x800c9578
    centers = overlay[start:start + 4*12]
    if len(centers) != 48:
        raise ValueError("truncated alley insect origins")
    for i, (x, y, z) in enumerate(struct.iter_unpack("<3i", centers)):
        if not (-280*4096 < x < -240*4096 and 200*4096 < z < 260*4096 and
                (-2*4096 < y < 0 if i == 0 else y == 0)):
            raise ValueError("invalid alley insect origin")
    # MUSHI.TIM contains both four-frame strips. The ground strip uses CLUT + 1.
    tim = disc.read("TIM/MUSHI.TIM")
    _, pixels, stride, height = indexed_tim(tim, 0)
    if (stride, height, struct.unpack_from("<H", tim, 18)[0]) != (64, 16, 2):
        raise ValueError("unexpected insect texture layout")
    return centers + tim[20:84] + pixels


def opening_assets(disc, body, indexed_tim):
    route = ((-1, 4), (-1, 3), (-2, 3), (-2, 2), (-2, 1))
    pairs = [tuple(sorted(pair)) for pair in pairwise(route)]
    pairs.extend([((-1, 3), (0, 3)), ((0, 3), (0, 4)), ((-1, 4), (0, 4))])
    # The southern curb crosses the z=120 boundary on the way to the alley.
    pairs.extend([((-1, 2), (-1, 3)), ((-2, 2), (-1, 2)), ((0, 2), (0, 3)), ((-1, 2), (0, 2))])
    # OPEN.DMS pans east over the road between the two pairs of chunks.
    scenery = {((-1, 3), (-1, 4)): ((0, 3), (0, 4)), ((-1, 2), (-1, 3)): ((0, 2), (0, 3)),
               ((-2, 3), (-1, 3)): ((-2, 2), (-1, 2))}
    street = old_town(disc, 78, pairs, scenery=scenery)
    origin, frames = transforms(disc, "ANIM/OPEN.DMS", (b"HERO",), [(0, 73)], local=True)
    track = b"".join(struct.pack("<11h", *camera, *hero) for camera, hero in frames)
    # MAP0_S00 state 74 plays clip 52 at four frames per second.
    look = disc.read("ANIM/HB_M0S00.ANM")[(926-676)*156:(973-676)*156]
    if len(look) != 47*156:
        raise ValueError("incomplete opening animation")
    pages = [prompt_data(disc, n, choices=False, map_bearings=True, subtitle=True, map_name="MAP0_S00")
             for n in range(15, 20)]
    data, points, count, _ = map_point_tables(disc, "MAP0_S00")
    if count <= 70:
        raise ValueError("missing opening event points")
    fade = 0x800dfae0-0x800c9578
    darkness = data[fade:fade+6*12]
    triggers = data[points+12*4:points+12*71]

    def silent_line(*numbers):
        lines = [prompt_data(disc, n, choices=False, map_bearings=True, subtitle=True, map_name="MAP0_S00")
                 for n in numbers]
        return dialogue(disc, lines, ())

    # PlayerState 84 -> MAP0_S00 status 0x164 -> animation 53.
    strike = disc.read("ANIM/HB_M0S00.ANM")[(973-676)*156:(994-676)*156]
    if len(strike) != 21*156:
        raise ValueError("missing match animation")

    return {
        "cafe.dat": old_town(disc, 83, [((0, 6),)], lit=True),
        "cafefilm.dat": movie_data(disc, "M3_02570"),
        "nightmare.dat": old_town(disc, 81, [((-7, 5), (-7, 6))], lit=True),
        # MapEvent_CutsceneAlleyNightmare closes the way back with THRF908.
        "ambush.dat": old_town(disc, 82, [((-7, 5), (-7, 6))], lit=True,
                               replacements={(-7, 6): (-7, 8)}),
        "alleyend.dat": old_town(disc, 80, [((-5, 5),)], lit=True),
        "alley.dat": b"SHA4" + strike + insect_data(disc, data, indexed_tim) + rain_texture(disc, indexed_tim),
        "matchtext.dat": silent_line(25, 30),
        "deadend.dat": silent_line(26),
        "stretcher.dat": silent_line(29),
        "alleyobject.dat": silent_line(31),
        "alleyfence.dat": silent_line(32),
        "wheelchair.dat": silent_line(33),
        "alleyremains.dat": silent_line(34),
        "streetblock.dat": silent_line(35),
        "wreck.dat": silent_line(37),
        "openingstreet.dat": street,
        "alleyentry.dat": old_town(disc, 79, [((-3, 5), (-3, 6))], lit=True),
        "openingfilm.dat": movie_data(disc, "M1_03500"),
        "opening.dat": struct.pack("<4s3i", b"SHO6", *origin) + track + look + darkness + triggers,
        "cheryl.dat": scene_model(disc, "SRL", "SRL", b"SHCH", 56),
        "cheryltext.dat": cheryl_dialogue(disc, body, data),
        "corpse.dat": nightmare_dialogue(disc, body, data),
        "sighting.dat": movie_data(disc, "M2_01190"),
        "footsteps.dat": silent_line(20),
        "redirect.dat": silent_line(24),
        "openingtext.dat": dialogue(disc, pages, ()),
    }
