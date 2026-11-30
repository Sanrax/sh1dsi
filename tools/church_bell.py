"""Convert the USA MAP1_S06 bell cue, subtitles and Old Town map."""
import math
import struct

from arena import loop_tone
from pickup import prompt_data


def subtract(base, ink):
    return sum(max(0, (base >> bit & 31) - (ink >> bit & 31)) << bit
               for bit in (0, 5, 10))


def map_art(disc):
    image = disc.read("TIM/MP_0TOWN.TIM")
    atlas = disc.read("TIM/MR_0TOWN.TIM")
    if (struct.unpack_from("<III4H", image) != (16, 9, 524, 0, 0, 256, 1) or
            struct.unpack_from("<I4H", image, 532) != (153612, 0, 0, 160, 480) or
            struct.unpack_from("<III4H", atlas) != (16, 8, 44, 0, 0, 16, 1) or
            struct.unpack_from("<I4H", atlas, 52) != (16396, 0, 0, 32, 256)):
        raise ValueError("unexpected Old Town map or marking atlas")
    colors = struct.unpack_from("<256H", image, 20)
    inks = struct.unpack_from("<16H", atlas, 20)
    columns = [(2*x+1)*5//16 for x in range(512)]
    rows = [(2*y+1)*5//8 for y in range(192)]
    background = [0x8000 | colors[image[544+(240+v)*320+u]] for v in rows for u in columns]

    def marking(x, y, tile, width, height):
        # Old Town entries in D_800AE8A0. XY is centered in the paper map,
        # while the 4-bit marking atlas supplies the subtractive ink.
        left, top = 160+2*x, 2*y
        x0, y0 = (8*left)//5, (4*top)//5
        x1, y1 = (8*(left+width)+4)//5, (4*(top+height)+4)//5
        pixels = []
        for v in rows[y0:y1]:
            for u in columns[x0:x1]:
                dx, dy = u-left, v-top
                ink = 0
                if 0 <= dx < width and 0 <= dy < height:
                    ax = tile+dx
                    ink = inks[(atlas[64+dy*64+ax//2] >> (4*(ax%2))) & 15]
                pixels.append(ink & 0x7fff)
        return (x0, y0, x1-x0, y1-y0), pixels

    # The school is circled on the way in and checked on reaching 1F.
    for tile in (16, 32):
        (x, y, w, h), pixels = marking(-67, 78, tile, 15, 31)
        for j in range(h):
            for i in range(w):
                at = (y+j)*512+x+i
                background[at] = 0x8000 | subtract(background[at], pixels[j*w+i])

    # func_80067914 projects Harry's fixed MAP1_S06 position onto the map.
    angle = (1864-1024)*math.tau/4096
    s, c = math.sin(angle), math.cos(angle)
    points = [(74+math.floor(x), 324+2*math.floor(y)) for x, y in
              ((6*s, -6*c), (4*c-6*s, 4*s+6*c), (-4*c-6*s, -4*s+6*c))]

    def edge(a, b, x, y):
        return (b[0]-a[0])*(y-a[1]) - (b[1]-a[1])*(x-a[0])

    a, b, c = points
    area = edge(b, c, *a)
    for y in range(122, 138):
        for x in range(50, 68):
            sx, sy = (2*x+1)*5/8, (2*y+1)*5/4
            weights = [edge(p, q, sx, sy)/area for p, q in ((b,c), (c,a), (a,b))]
            if min(weights) >= 0:
                blue = round(31*weights[0])
                color = (blue << 10) | ((31-blue) << 5) if min(weights) > 0.1 else 0x0842
                background[y*512+x] = 0x8000 | color

    rect, ink = marking(13, 43, 16, 15, 31)
    return struct.pack("<4H", *rect) + struct.pack(f"<{len(ink)}H", *ink) + struct.pack("<98304H", *background)


def church_bell_data(disc):
    lines = b"".join(prompt_data(disc, n, choices=False, map_bearings=True,
                                 subtitle=True, boiler_return=True) for n in (22, 23))
    # Sfx 1480 starts in the boiler and remains audible over the map.
    return b"SHCB" + loop_tone(disc, "SND/MAP106.VAB", 65) + lines + map_art(disc)
