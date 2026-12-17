"""Run with PYTHONPATH=tools and a verified USA 1.1 CUE path."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import sys

from disc import open_disc
import old_town


def samples(groups, pages, cluts):
    faces = Counter()
    for (page, row, flags, state), quads in groups.items():
        data = pages[page]
        stride = len(data)//256
        for quad in quads:
            left, top, right, bottom = old_town.uv_bounds(quad)
            shape = tuple((x, y, z, u-left, v-top) for x, y, z, u, v in quad)
            pixels = b""
            if not flags & 4:
                assert right < 2*stride and bottom < 256
                pixels = bytes((data[y*stride+x//2] >> (4*(x & 1))) & 15
                               for y in range(top, bottom+1) for x in range(left, right+1))
            faces[shape, flags, state, tuple(cluts[page][row]), sha256(pixels).digest()] += 1
    return faces


compact = old_town.compact_pages


def check(groups, pages, cluts):
    before = samples(groups, pages, cluts)
    packed = compact(groups, pages, cluts)
    assert before == samples(packed, pages, cluts)
    used = {k[0] for k in packed}
    size = sum(len(pages[i]) for i in used)
    assert len(used) <= 7 and size <= old_town.TEXTURE_CAPACITY
    print(sum(before.values()), "faces preserved in", len(used), "pages,", size, "bytes")
    return packed


old_town.compact_pages = check
with open_disc(Path(sys.argv[1])) as disc:
    old_town.old_town(disc, 79, [((-3, 5), (-3, 6))])
