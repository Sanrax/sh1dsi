"""Prepare native inventory tiles from USA 1.1 BODYPROG, TMD and TIM files."""
from collections import Counter
from math import cos, sin, tau
from pathlib import Path
import re
import struct

from pickup import key_item_column, key_item_tile, model_corners, tim00_tile

def packaged_items():
    catalog = Path(__file__).resolve().parents[1] / "source/item_catalog.def"
    items = []
    for line in catalog.read_text().splitlines():
        if not line or line.startswith("//"):
            continue
        entry = re.fullmatch(r"ITEM\(\w+, (\d+), \w+, \d+, ([01])\)", line)
        if not entry:
            raise ValueError(f"invalid inventory entry: {line}")
        if entry[2] == "1":
            items.append(int(entry[1]))
    if not items or items != sorted(set(items)):
        raise ValueError("invalid inventory tile order")
    return tuple(items)


ITEMS = packaged_items()
BASE = 0x80024B60
WIDTH, HEIGHT = 52, 40


def item_text(body, table, index, size):
    ptr, = struct.unpack_from("<I", body, table-BASE+4*index)
    if not BASE <= ptr < BASE+len(body):
        raise ValueError("invalid inventory text address")
    text = body[ptr-BASE:body.index(0, ptr-BASE)].replace(b"\t", b"").replace(b"_", b" ")
    if len(text) >= size or text.count(b"\n") > 2:
        raise ValueError("unexpected inventory text length")
    return text.ljust(size, b"\0")


def rgb(color):
    return tuple((color >> bit) & 31 for bit in (0, 5, 10))


def project(corners, pitch, roll, heading):
    # Sample one pose of the rotating inventory model with its original
    # INV_ITEM_ROTATIONS tilt. model_corners returns the DSi camera basis.
    def rotate(x, y, angle):
        return x*cos(angle)-y*sin(angle), x*sin(angle)+y*cos(angle)

    def transform(x, y, z):
        x, y = rotate(x, -y, -roll)
        x, z = rotate(x, -z, heading)
        y, z = rotate(y, z, pitch)
        return x, y, z

    vertices = []
    for x, y, z, u, v, packed in struct.iter_unpack("<hhhBBI", corners):
        normal = [(((packed >> bit)+512) & 1023)-512 for bit in (0, 10, 20)]
        nx, ny, nz = transform(*normal)
        light = 0.64+max(0, -nx-ny-2*nz)/1400
        vertices.append((*transform(x, y, z), u, v, light))
    x, y = list(zip(*vertices))[:2]
    scale = min((2*WIDTH-4)/(max(x)-min(x)), (2*HEIGHT-4)/(max(y)-min(y)))
    cx, cy = (min(x)+max(x))/2, (min(y)+max(y))/2
    return [(round(WIDTH+(x-cx)*scale), round(HEIGHT+(y-cy)*scale), *attrs)
            for x, y, *attrs in vertices]


def raster(vertices, pixels, palette):
    # Host-only orthographic depth buffer at twice the target resolution.
    w = WIDTH*2
    image = [(0, 0, 0)]*(w*HEIGHT*2)
    depth = [float("inf")]*len(image)
    for i in range(0, len(vertices), 3):
        a, b, c = vertices[i:i+3]
        ax, ay = a[:2]
        bx, by = b[:2]
        cx, cy = c[:2]
        area = (bx-ax)*(cy-ay)-(cx-ax)*(by-ay)
        if not area:
            continue
        for y in range(min(ay, by, cy), max(ay, by, cy)+1):
            for x in range(min(ax, bx, cx), max(ax, bx, cx)+1):
                j = ((x-ax)*(cy-ay)-(y-ay)*(cx-ax))/area
                k = ((bx-ax)*(y-ay)-(by-ay)*(x-ax))/area
                if j < 0 or k < 0 or j+k > 1.000001:
                    continue
                z, u, v, light = (a[t]*(1-j-k)+b[t]*j+c[t]*k for t in range(2, 6))
                pos = y*w+x
                if depth[pos] <= z:
                    continue
                u, v = round(u), round(v)
                color = palette[(pixels[v*32+u//2] >> (4*(u&1))) & 15]
                if color:
                    image[pos] = tuple(min(31, round(channel*light)) for channel in rgb(color))
                    depth[pos] = z
    result = []
    for y in range(0, HEIGHT*2, 2):
        for x in range(0, w, 2):
            i = y*w+x
            result.append(tuple((sum(channel)+2)//4 for channel in zip(
                image[i], image[i+1], image[i+w], image[i+w+1])))
    return result


def item_icon(disc, body, item):
    # GameFs_UniqueItemModelLoad orders the medicine and melee models differently.
    model = {32: 33, 33: 32, 130: 133, 132: 130, 133: 131, 135: 132}.get(item, item)
    tmd = disc.read(f"ITEM/UNQ{model:02X}.TMD")
    _, nv, _, nn, offset, faces = struct.unpack_from("<6I", tmd, 12)
    material, page = struct.unpack_from("<H2xH", tmd, 18+offset)
    clut = material >> 6
    col, row = clut//4*64, clut%4*64
    if page == 15:
        pixels, colors = tim00_tile(disc, col, row, clut)
    elif page == 13:
        # The shared TIM07 page is 128 pixels wide and starts at U=128.
        tim = disc.read("ITEM/TIM07.TIM")
        image = 8 + struct.unpack_from("<I", tim, 8)[0]
        if struct.unpack_from("<I4H", tim, image) != (16396, 832, 0, 32, 256) or clut >= 8:
            raise ValueError("unexpected extra equipment atlas")
        col += 128
        start = image+12+(col-128)//2
        pixels = b"".join(tim[start+y*64:start+y*64+32] for y in range(row, row+64))
        colors = tim[20+clut*32:20+(clut+1)*32]
    elif page == 14:
        col = key_item_column(tmd, clut)
        pixels, colors = key_item_tile(disc, row, clut, column=col, town=item in (65, 66, 67, 68, 71, 72, 83, 84, 100))
    else:
        raise ValueError("unsupported inventory texture page")
    corners = model_corners(tmd, (nv, nn, faces), (material, page), row, row, u_offset=col)
    pitch, roll = struct.unpack_from("<2h", body, 0x800262FC-BASE+4*(item-32))
    vertices = project(corners, pitch*tau/4096, roll*tau/4096, tau/6)
    return raster(vertices, pixels, struct.unpack("<16H", colors))


def quantize(pixels, limit, start):
    # Weighted median cut. Separate CLUT ranges let the portrait change tint
    # without recoloring equipment or inventory tiles.
    counts = Counter(pixels)
    counts.pop((0, 0, 0), None)
    groups = [list(counts)]

    def span(group):
        return max((max(values)-min(values), i) for i, values in enumerate(zip(*group)))

    while len(groups) < limit:
        group = max(groups, key=lambda g: span(g)[0]**2*sum(counts[c] for c in g))
        width, axis = span(group)
        if not width:
            break
        groups.remove(group)
        group.sort(key=lambda c: c[axis])
        remaining = sum(counts[c] for c in group)
        for i, color in enumerate(group[:-1], 1):
            remaining -= 2*counts[color]
            if remaining <= 0:
                break
        groups.extend((group[:i], group[i:]))
    palette = bytearray()
    indices = {(0, 0, 0): 0}
    for i, group in enumerate(groups, start):
        total = sum(counts[c] for c in group)
        values = [round(sum(c[j]*counts[c] for c in group)/total) for j in range(3)]
        palette.extend(struct.pack("<H", values[0] | values[1]<<5 | values[2]<<10))
        indices.update(dict.fromkeys(group, i))
    return palette.ljust(2*limit, b"\0"), bytes(indices[c] for c in pixels)


def inventory_data(disc, body, indexed_tim):
    palette, pixels, stride, height = indexed_tim(disc.read("ITEM/HEROPIC2.TIM"), 1)
    if (stride, height) != (104, 152):
        raise ValueError("unexpected status portrait")
    colors = list(map(rgb, struct.unpack("<256H", palette)))
    # HealthStatusDraw uses UV (40,103)..(124,237). HEROPIC2 begins at
    # word 12 (pixel 24), row 103. Sample the original 84x134 window.
    face = []
    for y in range(60):
        for x in range(72):
            samples = [colors[pixels[(4*y+v)*134//240*stride + 16+(4*x+u)*84//288]]
                       for u in (1, 3) for v in (1, 3)]
            face.append(tuple((sum(channel)+2)//4 for channel in zip(*samples)))
    skin, portrait = quantize(face, 48, 1)
    # Index the subtractive scanline into the portrait palette on the host.
    tones = [(0, 0, 0)] + list(map(rgb, struct.unpack("<48H", skin)))
    shades = bytearray()
    for step in range(12):
        for color in tones:
            target = tuple(max(0, c - (12-step)*31//12) for c in color)
            shades.append(min(range(49), key=lambda i: sum((a-b)**2 for a,b in zip(tones[i], target))))
    icons = [c for item in ITEMS for c in item_icon(disc, body, item)]
    ink, tiles = quantize(icons, 143, 49)
    # Let the two outer slots recede into black using the same item palette.
    tones = list(map(rgb, struct.unpack("<143H", ink)))
    dim = bytearray(256)
    for i, color in enumerate(tones, 49):
        target = tuple(c//2 for c in color)
        dim[i] = 49 + min(range(len(tones)), key=lambda j: sum(
            (a-b)**2 for a, b in zip(tones[j], target)))
    data = bytearray(struct.pack("<4sI2x", b"SHI2", len(ITEMS))+skin+ink+portrait+shades+dim)
    for i, item in enumerate(ITEMS):
        data.extend(struct.pack("<B3x", item))
        data.extend(item_text(body, 0x800ADB60, item-32, 32))
        data.extend(item_text(body, 0x800ADE6C, item-32, 96))
        data.extend(tiles[i*WIDTH*HEIGHT:(i+1)*WIDTH*HEIGHT])
    return data
