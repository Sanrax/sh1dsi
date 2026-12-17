"""Convert the USA MAP0_S00 approach to the alley."""
from itertools import pairwise
import struct

from dms import transforms
from movie import movie_data
from old_town import old_town
from pickup import prompt_data
from room import map_point_tables
from xa import dialogue


def opening_assets(disc):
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
    if count <= 9:
        raise ValueError("missing opening event points")
    footsteps = b"".join(data[points+12*i:points+12*(i+1)] for i in (7, 8, 9, 5))
    question = prompt_data(disc, 20, choices=False, map_bearings=True, subtitle=True, map_name="MAP0_S00")
    return {
        "openingstreet.dat": street,
        "openingfilm.dat": movie_data(disc, "M1_03500"),
        "opening.dat": struct.pack("<4s3i", b"SHO2", *origin) + track + look + footsteps,
        "sighting.dat": movie_data(disc, "M2_01190"),
        "footsteps.dat": dialogue(disc, [question], ()),
        "openingtext.dat": dialogue(disc, pages, ()),
    }
