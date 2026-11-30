"""Convert Old Town and Balkan Church sectors for the DSi renderer."""
from collections import defaultdict
from itertools import combinations
from math import cos, isqrt, radians, sin
import struct

from room import ROOM_EDGE_HEIGHTS, model_directory

CHUNK_SIZE = 40 * 256
FLOOR_STEP = 64
TEXTURE_CAPACITY = (80+128)*1024
QUADS_PER_BLOCK = 16  # StreetChunkQuads in room.c
FLAUROS_BATCH, DRAWBRIDGE_KEY_BATCH = 38, 39  # Batch states in room.c.
# Follow Midwich Street south, then Bradbury and the alley behind Gordon's house.
SCHOOL_ROUTE = (
    ((-8, -5), (-7, -5)),
    ((-7, -6), (-7, -5)),
    ((-7, -6), (-6, -6)),
    ((-6, -6), (-5, -6)),
    ((-5, -6), (-5, -5)),
    ((-5, -5), (-5, -4)),
    ((-5, -4), (-4, -4)),
    # The Levin Street cut forces the route south to Bradbury and up Bachman.
    ((-4, -5), (-4, -4)),
    ((-4, -6), (-4, -5)),
    ((-4, -6), (-3, -6)),
    ((-3, -6), (-2, -6)),
    ((-2, -6), (-2, -5)),
    ((-2, -5), (-2, -4)),
    ((-2, -4), (-2, -3)),
    ((-2, -3), (-1, -3)),
    ((-1, -3), (0, -3)),
)


def plane_height(plane, x, z):
    rx, y, rz, _, sx, sz = plane
    return y + ((sx * (x-rx)) >> 12) + ((sz * (z-rz)) >> 12)


def chunk_collision(ipd, edges, cylinders, origin):
    data = memoryview(ipd)[0x54:]
    x, z, nv, ns, ne, nc, vp, sp, ep, cp, size, w, h, ap, _, _, hp, up = struct.unpack_from(
        "<ii4B4IH2BI2H2I", data
    )
    if (size, w, h) != (512, 20, 20):
        raise ValueError("unexpected Old Town collision grid")
    vertices = [struct.unpack_from("<3h", data, vp+6*i) for i in range(nv)]
    planes = [struct.unpack_from("<3hH2h", data, sp+12*i) for i in range(ns)]
    splits = []
    ox, oz = x-origin[0], z-origin[1]
    for i in range(ne):
        tx, tz, length, a, b, left, right = struct.unpack_from("<HHh4B", data, ep+10*i)
        if tx >> 14 or tz >> 14 or not (left < ns and (right < ns or right == 255)):
            raise ValueError("unexpected Old Town collision split")
        tx, tz = (tx^8192)-8192, (tz^8192)-8192
        ax, ay, az = vertices[a]
        bx, by, bz = vertices[b]
        splits.append((tx, tz, length, bx, bz, left, right, planes[left][3] >> 8 & 7))
        # Keep boundaries of surfaces that are too tall to step onto, plus
        # solid shapes that have no walkable height.
        if right == 255 or any(planes[i][3] & 0xe0 for i in (left, right)):
            walls = True
        else:
            walls = any(abs(plane_height(planes[left], px, pz) -
                            plane_height(planes[right], px, pz)) > 115
                        for px, pz in ((ax, az), (bx, bz)))
        if walls and (ax, az) != (bx, bz):
            edges.append((ax+ox, az+oz, bx+ox, bz+oz, tx, tz, ay, by))
    for i in range(nc):
        flags, px, _, pz, radius = struct.unpack_from("<H4h", data, cp+10*i)
        if flags not in (1, 6, 8) or radius <= 0:
            raise ValueError("unexpected Old Town obstacle")
        cylinders.append((px+ox, pz+oz, radius))

    # Sample the original cell query at quarter-metre intervals. The selected
    # surface keeps its source slope and reference point for runtime evaluation.
    samples = bytearray()
    for pz in range(FLOOR_STEP//2, CHUNK_SIZE, FLOOR_STEP):
        for px in range(FLOOR_STEP//2, CHUNK_SIZE, FLOOR_STEP):
            cell = pz//size*w + px//size
            si, ui, sj, uj = struct.unpack_from("<4h", data, ap+4*cell)
            candidates = set(data[up+ui:up+uj])
            cache = {}
            for i in data[hp+si:hp+sj]:
                if i >= ne:
                    continue
                tx, tz, length, bx, bz, left, right, key = splits[i]
                dx, dz = px-bx, pz-bz
                along = (tx*dx+tz*dz) >> 12
                side = (-tz*dx+tx*dz) >> 12
                off = max(0, -along, along-length)
                dist = isqrt(off*off+side*side)
                if key in cache:
                    prev_dist, prev_off, _ = cache[key]
                    if off:
                        if not (dist < prev_dist-6 or
                                (prev_off and dist < prev_dist+6 and off < prev_off)):
                            continue
                    elif dist >= prev_dist+(6 if prev_off else 0):
                        continue
                cache[key] = dist, off, left if side >= 0 else right
            candidates.update(entry[2] for entry in cache.values())
            ground = (i for i in candidates if i != 255 and not planes[i][3] & 0xe0)
            samples.append(min(ground, key=lambda i: (plane_height(planes[i], px, pz), i), default=255))
    return (ox, oz), planes, samples


def append_model(groups, model, materials, palettes, pose, offset, *, state=0):
    data, meshes, base, ptr = model
    for j in range(meshes):
        faces, nverts, _, _, prim, xy, z, _, _ = struct.unpack_from("<4B5I", data, ptr+24*j)
        vertices = []
        for v in range(nverts):
            coord = (*struct.unpack_from("<2h", data, xy+4*v),
                     *struct.unpack_from("<h", data, z+2*v))
            x, y, zz = [pose[9+a] + offset[a] +
                        (sum(pose[3*a+k]*coord[k] for k in range(3)) >> 12) for a in range(3)]
            vertices.append((2*x, -2*y, -2*zz))
        for k in range(faces):
            face = data[prim+20*k:prim+20*(k+1)]
            material = face[7] & 127
            row = int.from_bytes(face[2:4], "little") >> 6
            if material == 127:
                page, row, flags = 0, 0, 4
            else:
                page = materials[material]
                clut = palettes[page][row]
                flags = (2 if 0 in clut else 0) | (face[7] >> 7 if any(c & 0x8000 for c in clut) else 0)
            quad = []
            for corner in (0, 1, 3, 2):
                index = face[12+corner]-base
                if not 0 <= index < nverts:
                    raise ValueError("invalid Old Town vertex")
                uv = (0, 4, 8, 10)[corner]
                quad.append((*vertices[index], *face[uv:uv+2]))
            groups[page, row, flags, state].append(quad)


def packed_geometry(groups, pages, rows):
    """Prepack the same DS vertex commands used by the indoor room loader."""
    batches, chunks, commands = bytearray(), bytearray(), bytearray()
    for (page, row, flags, state), quads in sorted(groups.items(), key=lambda item: (item[0][2] & 1, item[0])):
        def tile(quad):
            x = sum(vertex[0] for vertex in quad)//8192
            z = sum(vertex[2] for vertex in quad)//8192
            return z, x

        batches.extend(struct.pack("<4BI", state, pages[page], rows[page, row], flags, len(quads)))
        ordered = sorted(quads, key=tile)
        for start in range(0, len(ordered), QUADS_PER_BLOCK):
            vertices = [vertex for quad in ordered[start:start+QUADS_PER_BLOCK] for vertex in quad]
            words = []
            previous = None
            for i in range(0, len(vertices), 2):
                pair = 0x00220022  # TEXCOORD before each vertex.
                where = len(words)
                words.append(pair)
                for shift, vertex in zip((8, 24), vertices[i:i+2]):
                    x, y, z, u, v = vertex
                    words.append((v << 20) | (u << 4))
                    if previous and z == previous[2]:
                        opcode, coord = 0x25, (x & 65535) | ((y & 65535) << 16)
                    elif previous and y == previous[1]:
                        opcode, coord = 0x26, (x & 65535) | ((z & 65535) << 16)
                    elif previous and x == previous[0]:
                        opcode, coord = 0x27, (y & 65535) | ((z & 65535) << 16)
                    else:
                        opcode, coord = 0x23, z & 0xffffffff
                        words.append((x & 65535) | ((y & 65535) << 16))
                    words.append(coord)
                    pair |= opcode << shift
                    previous = vertex
                words[where] = pair
            axes = list(zip(*vertices))[:3]
            chunks.extend(struct.pack("<6hH", *(min(a) for a in axes), *(max(a) for a in axes), len(words)))
            commands.extend(struct.pack(f"<{len(words)}I", *words))
    return struct.pack("<II", len(chunks)//14, len(commands)//4) + batches + chunks + commands


def normalize_cutouts(groups, textures, cluts):
    # The DS uses index zero for cutouts. Reindex a page with its common
    # key, and copy tiles with other keys to a small separate page.
    base_keys = defaultdict(lambda: defaultdict(int))
    for (page, row, flags, _), quads in groups.items():
        if flags & 2:
            keys = [i for i, color in enumerate(cluts[page][row]) if color == 0]
            if len(keys) == 1:
                base_keys[page][keys[0]] += len(quads)
    keys = {page: max(counts, key=counts.get) for page, counts in base_keys.items()}
    atlas_page = len(textures)
    tiles = defaultdict(list)
    remapped = defaultdict(list)
    atlas_rows, atlas_cluts = {}, []
    for (page, row, flags, state), quads in groups.items():
        palette = cluts[page][row]
        clear = [i for i, color in enumerate(palette) if color == 0]
        if not flags & 2 or clear == [keys.get(page, 0)]:
            remapped[page, row, flags, state].extend(quads)
            continue
        key = clear[0]
        if (page, row) not in atlas_rows:
            atlas_rows[page, row] = len(atlas_cluts)
            atlas_cluts.append(tuple(palette[i ^ key] for i in range(16)))
        for quad in quads:
            u, v = zip(*(vertex[3:] for vertex in quad))
            rect = min(u), min(v), max(u), max(v)
            tiles[page, row, rect].append((flags, state, quad))

    if tiles:
        # Several faces sample a subset of the same cutout. Keep one
        # copy when a larger rectangle already covers its UVs.
        kept = defaultdict(list)
        def area(tile):
            left, top, right, bottom = tile[2]
            return (right-left+1)*(bottom-top+1)

        for tile in sorted(tiles, key=area, reverse=True):
            page, row, (left, top, right, bottom) = tile
            for parent in kept[page, row]:
                a, b, c, d = parent[2]
                if a <= left and b <= top and c >= right and d >= bottom:
                    tiles[parent].extend(tiles.pop(tile))
                    break
            else:
                kept[page, row].append(tile)
        stride = 64
        atlas = bytearray(stride*256)
        shelves = []
        used_height = 0
        for page, row, rect in sorted(tiles, key=lambda key: (key[2][1]-key[2][3], key[2][0]-key[2][2])):
            left, top, right, bottom = rect
            width, height = right-left+1, bottom-top+1
            if width > 2*stride:
                raise ValueError("Old Town cutout tile is wider than the atlas")
            for shelf in shelves:
                if shelf[0]+width <= 2*stride and shelf[2] >= height:
                    break
            else:
                shelf = [0, used_height, height]
                shelves.append(shelf)
                used_height += height
                if used_height > 256:
                    raise ValueError("Old Town cutout atlas exceeds 128 by 256")
            x, y, _ = shelf
            shelf[0] += width
            source_stride = len(textures[page])//256
            clear = [i for i, color in enumerate(cluts[page][row]) if color == 0]
            key = clear[0]
            for dy in range(height):
                for dx in range(width):
                    u, v = left+dx, top+dy
                    source = textures[page][v*source_stride+u//2] >> (u % 2 * 4) & 15
                    index = 0 if source in clear else source ^ key if source in (0, key) else source
                    at, shift = (y+dy)*stride+(x+dx)//2, (x+dx) % 2 * 4
                    atlas[at] |= index << shift
            for flags, state, quad in tiles[page, row, rect]:
                remapped[atlas_page, atlas_rows[page, row], flags, state].append(
                    [(px, py, pz, x+u-left, y+v-top) for px, py, pz, u, v in quad])
    for page, key in keys.items():
        if key:
            mask = key | key << 4
            textures[page] = bytes(value ^ mask for value in textures[page])
            cluts[page] = [tuple(colors[i ^ key] for i in range(16)) for colors in cluts[page]]
    if tiles:
        # Some pages occupy only the upper rows. When texture VRAM is
        # full, place the atlas in an unused tail of another 128px page.
        used = {page for page, _, _, _ in remapped if page != atlas_page}
        if sum(len(textures[page]) for page in used)+len(atlas) > TEXTURE_CAPACITY:
            for page in sorted(used):
                if len(textures[page]) != len(atlas):
                    continue
                start = 1 + max(v for (p, _, flags, _), quads in remapped.items() if p == page and not flags & 4
                                for quad in quads for _, _, _, _, v in quad)
                if start+used_height > 256:
                    continue
                tail = stride*start
                pixels = bytearray(textures[page])
                pixels[tail:tail+stride*used_height] = atlas[:stride*used_height]
                textures[page] = pixels
                row_base = len(cluts[page])
                cluts[page].extend(atlas_cluts)
                for key in [k for k in remapped if k[0] == atlas_page]:
                    _, row, flags, state = key
                    remapped[page, row_base+row, flags, state] = [
                        [(x, y, z, u, v+start) for x, y, z, u, v in quad] for quad in remapped.pop(key)]
                break
            else:
                raise ValueError("Old Town cutouts exceed texture VRAM")
        else:
            textures.append(atlas)
            cluts.append(atlas_cluts)
    return remapped


def street_sector(disc, room, prefix, coordinates, external, external_models):
    cluts, textures, names = [], [], {}
    ax, az = coordinates[0]
    bx, bz = coordinates[-1]
    if (bx-ax, bz-az) not in ((0, 0), (1, 0), (0, 1)):
        raise ValueError("Old Town sectors require one chunk or two adjacent chunks")
    width, depth = (bx-ax+1)*CHUNK_SIZE, (bz-az+1)*CHUNK_SIZE
    origin = (ax*CHUNK_SIZE + width//2, az*CHUNK_SIZE + depth//2)
    groups = defaultdict(list)
    edges, cylinders, floors = [], [], []

    def material_page(path):
        if path not in names:
            tim = disc.read(path)
            magic, flags, length, _, _, colors, rows = struct.unpack_from("<III4H", tim)
            size, _, _, words, height = struct.unpack_from("<I4H", tim, 8+length)
            if (magic, flags, colors, height) != (16, 8, 16, 256) or words not in (32, 64):
                raise ValueError(f"unexpected Old Town texture layout for {path}")
            names[path] = len(textures)
            cluts.append(list(struct.iter_unpack("<16H", tim[20:20+32*rows])))
            textures.append(tim[20+length:8+length+size])
        return names[path]

    def materials(model_data):
        start, = struct.unpack_from("<I", model_data, 4)
        for i in range(model_data[3]):
            name = model_data[start+24*i:start+24*i+8].rstrip(b"\0").decode("ascii")
            yield material_page(f"BG/{name}.TIM")

    chunks = []
    for cx, cz in coordinates:
        data = disc.read(f"BG/{prefix}{cx&255:02X}{cz&255:02X}.IPD")
        if data[:4] != bytes((20, 0, cx&255, cz&255)):
            raise ValueError("unexpected Old Town chunk")
        lm, = struct.unpack_from("<I", data, 4)
        chunks.append((data, model_directory(data[lm:]), tuple(materials(data[lm:]))))
    external_materials = tuple(materials(external)) if external else ()
    for data, local, local_materials in chunks:
        x, z = struct.unpack_from("<ii", data, 0x54)
        offset = (x-origin[0], 0, z-origin[1])
        floors.append(chunk_collision(data, edges, cylinders, origin))
        infos, buffers = struct.unpack_from("<II", data, 20)
        for i in range(data[9]):
            buf = buffers+24*i
            instances, = struct.unpack_from("<I", data, buf+12)
            for j in range(data[buf]):
                model, *pose = struct.unpack_from("<I9h2x3i", data, instances+36*j)
                info = infos+16*model
                name = bytes(data[info+4:info+12]).rstrip(b"\0")
                models, mats = (external_models, external_materials) if data[info] else (local, local_materials)
                append_model(groups, models[name], mats, cluts, pose, offset)

    if room in (55, 56):
        # Map_WorldObjectsInit places the same save pad in both interiors.
        pad = model_directory(disc.read("BG/BG_ITEM.PLM"))[b"PAD_NEAR"]
        atlas = material_page("TIM/BG_ETC.TIM")
        position, rotation = ((116.3013, -0.905, 299.1139), 84.56) if room == 55 else (
            (18.3345, -0.9102, 14.1985), 10.5)
        angle = radians(rotation)
        c, s = round(4096*cos(angle)), round(4096*sin(angle))
        x, y, z = (int(p*4096) >> 4 for p in position)
        append_model(groups, pad, (0, atlas), cluts, (c, 0, s, 0, 4096, 0, -s, 0, c, x, y, z),
                     (-origin[0], 0, -origin[1]))
    if room == 56:
        _, models, materials = chunks[0]
        # MAP2_S01 places both altar props from the local ER0000 model list.
        for name, position, rotation, state in (
            (b"ITEM_HID", (19.8289, -1.3633, 24.0735), 0, FLAUROS_BATCH),
            (b"KEY_HIDE", (20.073, -0.858, 24.1469), 23, DRAWBRIDGE_KEY_BATCH),
        ):
            angle = radians(rotation)
            c, s = round(4096*cos(angle)), round(4096*sin(angle))
            x, y, z = (int(p*4096) >> 4 for p in position)
            append_model(groups, models[name], materials, cluts, (c, 0, s, 0, 4096, 0, -s, 0, c, x, y, z),
                         (-origin[0], 0, -origin[1]), state=state)

    # Keep the collision perimeter until an overlapping sector is loaded.
    dx, dz = width//2, depth//2
    for ax, az, bx, bz, tx, tz in ((-dx, -dz, -dx, dz, 0, -4096),
                                   (dx, dz, dx, -dz, 0, 4096),
                                   (-dx, dz, dx, dz, -4096, 0),
                                   (dx, -dz, -dx, -dz, 4096, 0)):
        edges.append((ax, az, bx, bz, tx, tz, -8192, -8192))

    groups = normalize_cutouts(groups, textures, cluts)
    used = defaultdict(set)
    for page, row, _, _ in groups:
        used[page].add(row)
    # Harry occupies part of slot 0. Fill it with whole pages and map the
    # remaining pages into the dedicated slot 1 bank.
    # Dahlia's skin and the two inspection models share the end of bank D.
    capacity0, capacity1 = 80*1024, (108 if room == 56 else 128)*1024
    slot0 = next((p for k in range(len(used), 0, -1) for p in combinations(sorted(used), k)
                  if sum(len(textures[i]) for i in p) <= capacity0 and
                  sum(len(textures[i]) for i in used if i not in p) <= capacity1), None)
    if not slot0:
        raise ValueError(f"Old Town texture pages exceed VRAM at {coordinates}")
    order = (*slot0, *(i for i in sorted(used) if i not in slot0))
    page_map, row_map = {}, {}
    pages, texture, palette = [], bytearray(), bytearray()
    for page, original in enumerate(order):
        pixels = textures[original]
        rows = sorted(used[original])
        page_map[original] = page
        pages.append((len(texture), len(pixels)//128, len(palette)//32, len(rows)))
        texture.extend(pixels)
        for index, row in enumerate(rows):
            row_map[original, row] = index
            palette.extend(struct.pack("<16H", *cluts[original][row]))
    if len(palette) > 64*32:
        raise ValueError(f"Old Town scenery palettes overlap Harry at {coordinates}")

    geometry = packed_geometry(groups, page_map, row_map)
    result = bytearray(struct.pack("<4sHHII", b"SHME", len(pages), len(groups), len(texture), len(palette)))
    result.extend(struct.pack("<BBHii", room, ROOM_EDGE_HEIGHTS, len(slot0), *origin))
    result.extend(b"".join(struct.pack("<IHHI", *p) for p in pages))
    result.extend(texture)
    result.extend(palette)
    result.extend(struct.pack("<H", len(edges)))
    result.extend(b"".join(struct.pack("<8h", *edge) for edge in edges))
    result.extend(struct.pack("<H", len(cylinders)))
    result.extend(b"".join(struct.pack("<3h", *cyl) for cyl in cylinders))
    result.extend(struct.pack("<H", len(floors)))
    for offset, planes, samples in floors:
        result.extend(struct.pack("<2hH", *offset, len(planes)))
        result.extend(b"".join(struct.pack("<5h", rx, y, rz, sx, sz) for rx, y, rz, _, sx, sz in planes))
        result.extend(samples)
    bounds = (origin[0]-dx, origin[1]-dz, origin[0]+dx, origin[1]+dz)
    return bounds, result + geometry


def old_town(disc, room, coordinates, *, prefix="THR"):
    external = disc.read("BG/THR_GLB.PLM") if prefix == "THR" else None
    models = model_directory(external) if external else {}
    sectors = [street_sector(disc, room, prefix, tiles, external, models) for tiles in coordinates]
    result = bytearray(struct.pack("<4sI", b"SHST", len(sectors)))
    offset = len(result) + len(sectors)*24
    for bounds, data in sectors:
        result.extend(struct.pack("<4i2I", *(16*v for v in bounds), offset, len(data)))
        offset += len(data)
    return result + b"".join(data for _, data in sectors)


def school_street(disc):
    return old_town(disc, 53, SCHOOL_ROUTE)


def gordon_yard(disc):
    return old_town(disc, 54, (((1, 9),),))


def gordon_house(disc):
    return old_town(disc, 55, (((2, 7), (3, 7)),))


def balkan_church(disc):
    return old_town(disc, 56, (((0, 0),),), prefix="ER")
