"""Convert Old Town and Balkan Church sectors for the DSi renderer."""
from collections import defaultdict
from itertools import combinations, groupby, pairwise
from math import cos, isqrt, radians, sin
import struct
import zlib

from room_format import bank_d_bytes, encode, HEIGHT_CYLINDERS, LIMITS
from room import (ROOM_EDGE_HEIGHTS, ROOM_NORMALS, RAISED_SPAN, controlled_edges, edge_stream,
                  batch_order, model_directory, prop_table, mesh_normals, corner_normal, lit_geometry)

CHUNK_SIZE = 40 * 256
FLOOR_STEP = 64
MAX_STEP_HEIGHT = 115
TEXTURE_CAPACITY = LIMITS["SceneBankC"]+LIMITS["SceneBankD"]
# THR_GLB.PLM flat road panels and the raised curb meshes used on
# either side of an IPD seam. Preserve their original instance poses.
ROAD_MODELS = {f"THR{i:04}".encode() for i in (1,2,3,4,5,6,7,8,10,11,20,21,22)}
QUADS_PER_BLOCK = 16  # StreetChunkQuads in room.c
FLAUROS_BATCH, DRAWBRIDGE_KEY_BATCH = 1, 2
DRAWBRIDGE_SPAN_BATCH, WHEELCHAIR_BATCH = 3, 4
TOWN_PROPS = {
    FLAUROS_BATCH: ("Pickup", 0), DRAWBRIDGE_KEY_BATCH: ("Pickup", 1),
    DRAWBRIDGE_SPAN_BATCH: "DrawbridgeSpan", WHEELCHAIR_BATCH: "Wheelchair",
    **{42+i: ("Pickup", i) for i in range(LIMITS["RoomPickupLimit"])},
    **{56+i: ("UntilEvent", 154+i) for i in range(3)},
    54: ("UntilEvent", 147), 55: ("UntilEvent", 148),
    50: "CafeInside", 51: "CafeIntact", 52: "CafeBroken", 53: "CafeOutside",
}
# Follow Midwich Street south, then Bradbury and the alley behind Gordon's house.
OLD_TOWN_ROUTE = (
    (-8, -5), (-7, -5), (-7, -6), (-6, -6), (-5, -6), (-5, -5), (-5, -4), (-4, -4),
    # The Levin Street cut forces the route south to Bradbury and up Bachman.
    (-4, -5), (-4, -6), (-3, -6), (-2, -6), (-2, -5), (-2, -4), (-2, -3), (-1, -3),
    # Bloch Street leads east to Orridge Bridge and its control room.
    (0, -3), (1, -3), (2, -3), (3, -3), (4, -3), (5, -3),
)


def plane_height(plane, x, z):
    rx, y, rz, _, sx, sz = plane
    return y + ((sx * (x-rx)) >> 12) + ((sz * (z-rz)) >> 12)


def chunk_collision(ipd, edges, cylinders, origin, collision_flags=1, *, seams):
    data = memoryview(ipd)[0x54:]
    x, z, nv, ns, ne, nc, vp, sp, ep, cp, size, w, h, ap, _, _, hp, up = struct.unpack_from(
        "<ii4B4IH2BI2H2I", data
    )
    if (size, w, h) != (512, 20, 20):
        raise ValueError("unexpected Old Town collision grid")
    vertices = [struct.unpack_from("<3h", data, vp+6*i) for i in range(nv)]
    planes = [struct.unpack_from("<3hH2h", data, sp+12*i) for i in range(ns)]
    splits, walls = [], []
    connected = set()
    ox, oz = x-origin[0], z-origin[1]
    for i in range(ne):
        tx, tz, length, a, b, left, right = struct.unpack_from("<HHh4B", data, ep+10*i)
        if not (left < ns and (right < ns or right == 255)):
            raise ValueError("unexpected Old Town collision split")
        trigger = (tx >> 14)*4+(tz >> 14)
        if not collision_flags & (1 << trigger):
            splits.append(None)
            continue
        tx, tz = tx & 0x3fff, tz & 0x3fff
        tx, tz = (tx^8192)-8192, (tz^8192)-8192
        ax, ay, az = vertices[a]
        bx, by, bz = vertices[b]
        splits.append((tx, tz, length, bx, bz, left, right, planes[left][3] >> 8 & 7))
        if right != 255:
            connected.update((left, right))
        # Keep boundaries of surfaces that are too tall to step onto, plus
        # solid shapes that have no walkable height.
        if right == 255 or any(planes[i][3] & 0xe0 for i in (left, right)):
            blocked = True
        else:
            blocked = any(abs(plane_height(planes[left], px, pz) -
                            plane_height(planes[right], px, pz)) > MAX_STEP_HEIGHT
                        for px, pz in ((ax, az), (bx, bz)))
        if blocked and (ax, az) != (bx, bz):
            walls.append((ax, ay, az, bx, by, bz, tx, tz, left, right))
    for i in range(nc):
        flags, px, py, pz, radius = struct.unpack_from("<H4h", data, cp+10*i)
        if (flags & 0xe0) or radius <= 0:
            raise ValueError("unexpected Old Town obstacle")
        if collision_flags & (1 << ((flags >> 8) & 15)):
            cylinders.append((px+ox, pz+oz, radius, py))

    def ground_at(px, pz):
        cell = pz//size*w + px//size
        si, ui, sj, uj = struct.unpack_from("<4h", data, ap+4*cell)
        candidates = set(data[up+ui:up+uj])
        cache = {}
        for i in data[hp+si:hp+sj]:
            if i >= ne or splits[i] is None:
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
        ground = (i for i in candidates if i != 255 and not planes[i][3] & 0xe0 and
                  collision_flags & (1 << ((planes[i][3] >> 11) & 15)))
        return ground

    # A missing right surface only ends the current collision layer. A
    # flush patch such as a mat can have continuous support underneath.
    def level_patch(ax, az, bx, bz, height, left):
        if left in connected or planes[left][4:] != (0, 0) or planes[left][1] != height:
            return False
        step_count = 1 + max(abs(ax-bx), abs(az-bz))//FLOOR_STEP
        for i in range(step_count+1):
            px, pz = ax+(bx-ax)*i//step_count, az+(bz-az)*i//step_count
            if not (0 < px < CHUNK_SIZE and 0 < pz < CHUNK_SIZE):
                return False
            if not any(j != left and planes[j][1] == height and planes[j][4:] == (0, 0)
                       for j in ground_at(px, pz)):
                return False
        return True

    for ax, ay, az, bx, by, bz, tx, tz, left, right in walls:
        edge = (ax+ox, az+oz, bx+ox, bz+oz, tx, tz, ay, by)
        if right == 255 and ay == by and not planes[left][3] & 0xe0:
            if ax == bx and ax in (0, CHUNK_SIZE):
                seams[len(edges)] = ((ox, oz), 0, ax)
            elif az == bz and az in (0, CHUNK_SIZE):
                seams[len(edges)] = ((ox, oz), 1, az)
            elif level_patch(ax, az, bx, bz, ay, left):
                continue
        edges.append(edge)

    # Sample the original cell query at quarter-metre intervals. The selected
    # surface keeps its source slope and reference point for runtime evaluation.
    samples = bytearray()
    for pz in range(FLOOR_STEP//2, CHUNK_SIZE, FLOOR_STEP):
        for px in range(FLOOR_STEP//2, CHUNK_SIZE, FLOOR_STEP):
            samples.append(min(ground_at(px, pz), key=lambda i: (plane_height(planes[i], px, pz), i), default=255))
    return (ox, oz), planes, samples


def sampled_floor(floor, x, z):
    planes, samples = floor
    row_width = CHUNK_SIZE//FLOOR_STEP
    i = samples[z//FLOOR_STEP*row_width+x//FLOOR_STEP]
    return None if i == 255 else plane_height(planes[i], x, z)


def tile_seam_walls(edges, seams, floors):
    tiles = {origin: (planes, samples) for origin, planes, samples in floors}
    for i, edge in enumerate(edges):
        if i not in seams:
            yield edge
            continue
        origin, axis, boundary = seams[i]
        neighbor_offset = list(origin)
        neighbor_offset[axis] += CHUNK_SIZE if boundary else -CHUNK_SIZE
        neighbor = tiles.get(tuple(neighbor_offset))
        if neighbor is None:
            yield edge
            continue

        # The source split has no surface on the other side of this IPD.
        # Keep the parts where the adjacent IPD has no level continuation.
        across = CHUNK_SIZE-FLOOR_STEP//2 if boundary else FLOOR_STEP//2
        other_across = CHUNK_SIZE-across
        along = 1-axis
        first, last = edge[along]-origin[along], edge[along+2]-origin[along]
        low, high = sorted((first, last))
        if low < 0 or high > CHUNK_SIZE:
            yield edge
            continue
        splits = [low, *range((low//FLOOR_STEP+1)*FLOOR_STEP, high, FLOOR_STEP), high]

        def blocks_walking(span):
            middle = (span[0]+span[1])//2
            here = (across, middle) if axis == 0 else (middle, across)
            there = (other_across, middle) if axis == 0 else (middle, other_across)
            height = sampled_floor(tiles[origin], *here)
            other_height = sampled_floor(neighbor, *there)
            return (height is None or other_height is None or
                    abs(height-edge[6]) > MAX_STEP_HEIGHT or abs(other_height-height) > MAX_STEP_HEIGHT)

        for blocks, spans in groupby(pairwise(splits), blocks_walking):
            if not blocks:
                continue
            start, end = next(spans)
            for _, end in spans:
                pass
            if first > last:
                start, end = end, start
            segment = list(edge)
            segment[along] = origin[along]+start
            segment[along+2] = origin[along]+end
            yield tuple(segment)


def append_model(groups, model, materials, palettes, pose, offset, *, state=0, lit=False):
    data, meshes, base, ptr, layer, model_flags = model
    if model_flags & 0x30:
        raise ValueError("unsupported fixed-color sector model")
    for j in range(meshes):
        faces, nverts, n, count, prim, xy, z, normal_ptr, refs = struct.unpack_from("<4B5I", data, ptr+24*j)
        if lit:
            normals = mesh_normals(data, pose, state, n, count, normal_ptr)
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
                vertex = (*vertices[index], *face[uv:uv+2])
                if lit:
                    vertex += (corner_normal(data, refs, normals, face, corner),)
                quad.append(vertex)
            groups[page, row, flags | layer, state].append(quad)


def tile(quad):
    x = sum(vertex[0] for vertex in quad)//8192
    z = sum(vertex[2] for vertex in quad)//8192
    return z, x


def shaded_geometry(groups, pages, rows, local):
    vertices, normals = defaultdict(bytearray), defaultdict(bytearray)
    for (page, row, flags, state), quads in groups.items():
        key = state, pages[page], rows[page, row], flags
        for quad in sorted(quads, key=tile):
            for x, y, z, u, v, normal in quad:
                vertices[key].extend(struct.pack("<3hBB", x, y, z, u, v))
                normals[key].extend(normal)
    return lit_geometry(vertices, normals, local, point_limit=LIMITS["StreetLightLimit"])


GX_QUADS, GX_QUAD_STRIP = 1, 3


def quad_runs(quads):
    """Keep face order. A strip can only reuse an edge with identical XYZ and UV."""
    first = 0
    plain = []
    while first < len(quads):
        # Try all cyclic rotations of the first face, preserving winding.
        face = quads[first]
        longest = []
        for j in range(4):
            a, b, c, d = face[j:]+face[:j]
            run = [a, b, d, c]
            for quad in quads[first+1:]:
                for k in range(4):
                    if quad[k] != run[-2] or quad[(k+1)%4] != run[-1] or run[-2] == run[-1]:
                        continue
                    run.extend((quad[(k+3)%4], quad[(k+2)%4]))
                    break
                else:
                    break
            if len(run) > len(longest):
                longest = run
        if len(longest) == 4:
            plain.extend(face)
        else:
            if plain:
                yield GX_QUADS, plain
                plain = []
            yield GX_QUAD_STRIP, longest
        first += len(longest)//2 - 1
    if plain:
        yield GX_QUADS, plain


def pack_pairs(vertices, words):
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


def chunk_commands(quads, vertices, static_opaque):
    # Each block can be culled separately. Start and finish in the GL_QUADS
    # mode established by roomDraw, and restart the strip at each new run.
    words = []
    if static_opaque:
        mode = GX_QUADS
        for kind, run in quad_runs(quads):
            if kind == GX_QUAD_STRIP or kind != mode:
                words.extend((0x4041, kind))  # FIFO_END, FIFO_BEGIN
            pack_pairs(run, words)
            mode = kind
        if mode == GX_QUAD_STRIP:
            words.extend((0x4041, GX_QUADS))
    # Mode switches can cost more than a full VTX_16 on short runs.
    if not words or len(words) > 14*len(quads):
        words.clear()
        pack_pairs(vertices, words)
    return words


def packed_geometry(groups, pages, rows, local):
    """Prepack the same DS vertex commands used by the indoor room loader."""
    batches, chunks, commands = bytearray(), bytearray(), bytearray()
    for (page, row, flags, state), quads in sorted(groups.items(), key=lambda item: (batch_order(item[0][2]), item[0])):
        batches.extend(struct.pack("<4BI", local[state], pages[page], rows[page, row], flags, len(quads)))
        ordered = sorted(quads, key=tile)
        for start in range(0, len(ordered), QUADS_PER_BLOCK):
            block = ordered[start:start+QUADS_PER_BLOCK]
            vertices = [vertex for quad in block for vertex in quad]
            words = chunk_commands(block, vertices, state == 0 and not (flags & 1))
            axes = list(zip(*vertices))[:3]
            chunks.extend(struct.pack("<6hH", *(min(a) for a in axes), *(max(a) for a in axes), len(words)))
            commands.extend(struct.pack(f"<{len(words)}I", *words))
    return struct.pack("<II", len(chunks)//14, len(commands)//4) + batches + chunks + commands


def uv_bounds(quad):
    u, v = zip(*(vertex[3:5] for vertex in quad))
    return min(u), min(v), max(u), max(v)


def resize_texture_pages(groups, textures):
    # A packed page is always 256 rows tall. Drop a full half of a 256px
    # page if every textured face samples the other half.
    limits = {}
    for (page, _, flags, _), quads in groups.items():
        if flags & 4:
            continue
        low, high = limits.get(page, (255, 0))
        for quad in quads:
            left, _, right, _ = uv_bounds(quad)
            low, high = min(low, left), max(high, right)
        limits[page] = low, high
    for page, (low, high) in limits.items():
        if len(textures[page]) != 32768 or low//128 != high//128:
            continue
        first = low//128*64
        data = textures[page]
        textures[page] = b"".join(data[y*128+first:y*128+first+64] for y in range(256))
        if first:
            for key in groups:
                if key[0] == page and not key[2] & 4:
                    groups[key] = [[(x,y,z,u-128,v,*rest) for x,y,z,u,v,*rest in quad] for quad in groups[key]]


def free_rectangle(rows, page_width, width, height):
    if width > page_width:
        return None
    full = (1 << page_width)-1
    for y in range(257-height):
        occupied = 0
        for row in rows[y:y+height]:
            occupied |= row
        run = full ^ occupied
        # Intersect the available rows and find a run of width bits.
        step = 1
        while step*2 <= width and run:
            run &= run >> step
            step *= 2
        run &= run >> (width-step)
        if run:
            return (run & -run).bit_length()-1, y
    return None


def normalize_cutouts(groups, textures, cluts):
    # The DS uses index zero for cutouts. Reindex each page for its most
    # common key. Copy alternate-key rectangles without touching texels
    # referenced by existing faces on that page.
    base_keys = defaultdict(lambda: defaultdict(int))
    for (page, row, flags, _), quads in groups.items():
        if flags & 2:
            clear = [i for i, color in enumerate(cluts[page][row]) if color == 0]
            if len(clear) == 1:
                base_keys[page][clear[0]] += len(quads)
    keys = {page: max(counts, key=counts.get) for page, counts in base_keys.items()}
    remapped = defaultdict(list)
    tiles = defaultdict(list)
    for (page, row, flags, state), quads in groups.items():
        palette = cluts[page][row]
        clear = [i for i, color in enumerate(palette) if color == 0]
        if not flags & 2 or clear == [keys.get(page, 0)]:
            remapped[page, row, flags, state].extend(quads)
        else:
            for quad in quads:
                tiles[page, row, uv_bounds(quad)].append((flags, state, quad))

    source_textures, source_cluts = tuple(map(bytes, textures)), tuple(cluts)
    for page, key in keys.items():
        if key:
            mask = key | key << 4
            textures[page] = bytes(value ^ mask for value in textures[page])
            cluts[page] = [tuple(colors[i ^ key] for i in range(16)) for colors in cluts[page]]

    return pack_tiles(tiles, page_occupancy(remapped), remapped, textures, cluts, source_textures, source_cluts)


def page_occupancy(groups):
    occupied = {}
    for (page, _, flags, _), quads in groups.items():
        rows = occupied.setdefault(page, [0]*256)
        if flags & 4:
            continue
        for quad in quads:
            left, top, right, bottom = uv_bounds(quad)
            mask = ((1 << (right-left+1))-1) << left
            for y in range(top, bottom+1):
                rows[y] |= mask
    return occupied


def compact_pages(groups, textures, cluts):
    # A sparse page can share the unused pixels on the other pages. Move
    # whole UV rectangles after normalizing transparency, keeping all indices.
    occupied = page_occupancy(groups)
    fixed = {page for page, _, flags, _ in groups if flags & 4}
    candidates = set(occupied)-fixed
    if not candidates:
        raise ValueError("no relocatable Old Town texture page")
    # Occupied area alone does not predict whether wide rectangles fit.
    # Keep trial writes private until a whole page can be retired.
    before = sum(len(textures[i]) for i in occupied)
    for src in sorted(candidates, key=lambda i: (-len(textures[i]), sum(r.bit_count() for r in occupied[i]), i)):
        space = {i: rows.copy() for i, rows in occupied.items() if i != src}
        pixels, colors = list(map(bytes, textures)), cluts.copy()
        result = relocate_page(src, groups, space, pixels, colors)
        if result is not None and (len(space) < len(occupied) or sum(len(pixels[i]) for i in space) < before):
            textures[:], cluts[:] = pixels, colors
            return result
    if before <= TEXTURE_CAPACITY:
        # Two half-width pages fit side by side without any extra VRAM.
        halves = sorted(i for i in candidates if len(textures[i]) == 128*128)
        if len(halves) >= 2:
            a, b = halves[:2]
            textures[a] = b"".join(textures[p][i:i+64] for i in range(0, 128*128, 64) for p in (a, b))
            offset = len(cluts[a])
            cluts[a] = [*cluts[a], *cluts[b]]
            for page, row, flags, state in list(groups):
                if page == b:
                    moved = groups.pop((page, row, flags, state))
                    groups[a, row+offset, flags, state] = [
                        [(x, y, z, u+128, v, *rest) for x, y, z, u, v, *rest in quad] for quad in moved]
            return groups
    raise ValueError("Old Town texture pages cannot be compacted")


def relocate_page(src, groups, occupied, textures, cluts):
    remapped = defaultdict(list)
    tiles = defaultdict(list)
    for (page, row, flags, state), quads in groups.items():
        if page != src:
            remapped[page, row, flags, state].extend(quads)
        else:
            for quad in quads:
                tiles[page, row, uv_bounds(quad)].append((flags, state, quad))
    return pack_tiles(tiles, occupied, remapped, textures, cluts)


def pack_tiles(tiles, occupancy, remapped, textures, cluts, source_textures=None, source_cluts=None):
    cutouts = source_textures is not None
    if not cutouts:
        source_textures, source_cluts = textures, cluts
    # Group contained rectangles before packing so the same pixels used
    # by multiple faces only occupy one destination rectangle.
    kept = defaultdict(list)
    for tile in sorted(tiles, key=lambda k: ((k[2][2]-k[2][0]+1)*(k[2][3]-k[2][1]+1)), reverse=True):
        page, row, (left, top, right, bottom) = tile
        for parent in kept[page, row]:
            a, b, c, d = parent[2]
            if a <= left and b <= top and c >= right and d >= bottom:
                tiles[parent].extend(tiles.pop(tile))
                break
        else:
            kept[page, row].append(tile)

    destinations = defaultdict(set)
    size = sum(len(textures[p]) for p in occupancy)
    for src, row, rect in sorted(tiles, key=lambda k: (k[2][1]-k[2][3], k[2][0]-k[2][2])):
        left, top, right, bottom = rect
        width, height = right-left+1, bottom-top+1
        # Reuse palettes where possible. This also keeps batches small.
        for dst in sorted(occupancy, key=lambda page: (page not in destinations[src,row], page != src, page)):
            position = free_rectangle(occupancy[dst], len(textures[dst])//128, width, height)
            if position is not None:
                break
        else:
            page_bytes = (128 if width <= 128 else 256)*128
            if size+page_bytes > TEXTURE_CAPACITY:
                if not cutouts:
                    return None
                raise ValueError("Old Town cutouts exceed texture VRAM")
            dst = len(textures)
            textures.append(bytearray(page_bytes))
            cluts.append([])
            occupancy[dst] = [0]*256
            position = (0, 0)
            size += page_bytes
        x, y = position
        mask = ((1 << width)-1) << x
        for line in range(y, y+height):
            occupancy[dst][line] |= mask
        palette = source_cluts[src][row]
        clear = {i for i, color in enumerate(palette) if color == 0} if cutouts else {0}
        key = min(clear)
        colors = tuple(palette[i ^ key] for i in range(16))
        if colors not in cluts[dst]:
            cluts[dst] = [*cluts[dst], colors]
        mapped = cluts[dst].index(colors)
        if not isinstance(textures[dst], bytearray):
            textures[dst] = bytearray(textures[dst])
        data = textures[dst]
        source_stride, stride = len(source_textures[src])//256, len(data)//256
        for dy in range(height):
            for dx in range(width):
                u, v = left+dx, top+dy
                index = (source_textures[src][v*source_stride+u//2] >> (4*(u&1))) & 15
                index = 0 if index in clear else index ^ key
                at, shift = (y+dy)*stride+(x+dx)//2, 4*((x+dx)&1)
                data[at] = (data[at] & ~(15 << shift)) | (index << shift)
        for flags, state, quad in tiles[src, row, rect]:
            remapped[dst, mapped, flags, state].append(
                [(px, py, pz, x+u-left, y+v-top, *rest) for px, py, pz, u, v, *rest in quad])
        destinations[src,row].add(dst)
    return remapped


def world_pose(body, position, angles):
    return world_fixed_pose(body, tuple(int(v*4096) for v in position),
                            tuple(int(v*4096/360) for v in angles))


def world_fixed_pose(body, position, angles):
    # WorldObjects_Add stores X and Z angles in Q10. WorldObjects_Draw
    # expands them for Math_RotMatrixZxyNeg (USA 0x80096C94). Match the
    # libkmath signed products and truncation of each sum toward zero.
    table = struct.unpack_from("<4096h", body, 0x8002ba04-0x80024b60)
    if table[::1024] != (0, 4096, 0, -4096):
        raise ValueError("unexpected world rotation table")
    x, y, z = (-v for v in angles)
    x, z = -(-x & ~3), -(-z & ~3)

    def sine(a):
        return table[a & 4095]

    def cosine(a):
        return sine(a+1024)

    def half(v):
        return (v+(v < 0)) >> 1

    plus, minus = sine(x)+4096, sine(x)-4096
    a, b = sine(z+y)*plus >> 12, cosine(z+y)*plus >> 12
    c, d = sine(z-y)*minus >> 12, -cosine(z-y)*minus >> 12
    return (half(b+d), half(a-c), -sine(y)*cosine(x) >> 12,
            -sine(z)*cosine(x) >> 12, cosine(z)*cosine(x) >> 12, sine(x),
            half(a+c), half(d-b), cosine(y)*cosine(x) >> 12,
            *(v >> 4 for v in position))


def street_sector(disc, room, prefix, coordinates, external, external_models, scenery=(), lit=False, replacements=None, objects=None, road_edges=()):
    cluts, textures, names = [], [], {}
    ax, az = coordinates[0]
    bx, bz = coordinates[-1]
    junction = (bx-ax, bz-az) == (1, 1)
    if (bx-ax, bz-az) not in ((0, 0), (1, 0), (0, 1), (1, 1)) or tuple(coordinates) != tuple(
            (x, z) for x in range(ax, bx+1) for z in range(az, bz+1)):
        raise ValueError("Old Town sectors require a complete rectangle of up to four chunks")
    width, depth = (bx-ax+1)*CHUNK_SIZE, (bz-az+1)*CHUNK_SIZE
    origin = (ax*CHUNK_SIZE + width//2, az*CHUNK_SIZE + depth//2)
    groups = defaultdict(list)
    pivots = {}
    edges, cylinders, floors = [], [], []
    seams = {}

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
    for cx, cz in (*coordinates, *scenery, *road_edges):
        sx, sz = replacements.get((cx, cz), (cx, cz)) if replacements else (cx, cz)
        data = disc.read(f"BG/{prefix}{sx&255:02X}{sz&255:02X}.IPD")
        if data[:4] != bytes((20, 0, sx&255, sz&255)):
            raise ValueError("unexpected Old Town chunk")
        if (sx, sz) != (cx, cz):
            # WorldMap_ChunkSet relocates both local geometry and collision.
            struct.pack_into("<ii", data, 0x54, cx*CHUNK_SIZE, cz*CHUNK_SIZE)
        lm, = struct.unpack_from("<I", data, 4)
        chunks.append((data, model_directory(data[lm:]), tuple(materials(data[lm:]))))
    external_materials = tuple(materials(external)) if external else ()
    for data, local, local_materials in chunks:
        x, z = struct.unpack_from("<ii", data, 0x54)
        offset = (x-origin[0], 0, z-origin[1])
        # MAP2_S00 flag 163 selects the stair landing to the control room.
        flags = 1 | (1 << 2) if (x, z) == (4*CHUNK_SIZE, -3*CHUNK_SIZE) else 1
        cell = (x//CHUNK_SIZE, z//CHUNK_SIZE)
        road = cell in road_edges
        adjacent = road or cell in scenery
        visible = defaultdict(list) if adjacent else groups
        if not adjacent:
            floors.append(chunk_collision(data, edges, cylinders, origin, flags, seams=seams))
        infos, buffers = struct.unpack_from("<II", data, 20)
        for i in range(data[9]):
            buf = buffers+24*i
            instances, = struct.unpack_from("<I", data, buf+12)
            for j in range(data[buf]):
                model, *pose = struct.unpack_from("<I9h2x3i", data, instances+36*j)
                if model >= data[8]:
                    raise ValueError("invalid Old Town model index")
                info = infos+16*model
                name = bytes(data[info+4:info+12]).rstrip(b"\0")
                if road and (not data[info] or name not in ROAD_MODELS):
                    continue
                models, mats = (external_models, external_materials) if data[info] else (local, local_materials)
                # WorldMap_ModelLinkObjectLists can leave a valid instance unlinked.
                # WorldMap_Draw skips null headers, including the THR01FF near models.
                header = models.get(name)
                if header is not None:
                    append_model(visible, header, mats, cluts, pose, offset, lit=lit)
        if adjacent:
            # Include the view across a sector edge without duplicating its
            # collision. Vertex coordinates are local signed Q9.
            reach = (16 if road else 14)*512
            # Keep shared road and sidewalk materials across the seam.
            # Additional facades must fit the renderer's seven page slots.
            resident = {key[0] for key in groups}
            for key, quads in visible.items():
                if not road and key[0] not in resident and len(resident) >= LIMITS["RoomPageLimit"]:
                    continue
                for quad in quads:
                    if any(abs(x) <= width+reach and abs(z) <= depth+reach for x, _, z, *_ in quad):
                        resident.add(key[0])
                        groups[key].append(quad)

    common = None
    for cell, (data, models, pages) in zip(coordinates, chunks):
        for name, state, pose in (objects or {}).get(cell, ()):
            if name in models:
                model, source_pages = models[name], pages
            else:
                if common is None:
                    common = model_directory(disc.read("BG/BG_ITEM.PLM"))
                model = common[name]
                source_pages = (0, material_page("TIM/BG_ETC.TIM"))
            if state:
                x, y, z = pose[9:]
                pivots[state] = (2*(x-origin[0]), -2*y, 2*(origin[1]-z))
            append_model(groups, model, source_pages, cluts, pose, (-origin[0], 0, -origin[1]),
                         state=state, lit=lit)

    if room == 83:
        # MAP0_S01 CutsceneObjects_Add selects scenery at the two window cuts.
        _, models, room_pages = chunks[coordinates.index((0, 6))]
        pose = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096, 0, 0, 280*256)
        def walls(state, names, pages):
            pivots[state] = (0, 0, 0)
            for name in names:
                append_model(groups, models[name], pages, cluts, pose, (-origin[0], 0, -origin[1]),
                             state=state, lit=lit)

        walls(50, (b"IN1_HIDE",), room_pages)
        walls(51, (b"IN_BLD1_",), room_pages)
        walls(52, (b"BRK_BLD1", b"BRK_GLS1", b"BRK_GLS2"), room_pages)

        # The four counter props are in the neighboring IPD. Drinks share BG_ITEM.
        other = disc.read("BG/THRFF06.IPD")
        items = other[struct.unpack_from("<I", other, 4)[0]:]
        models = model_directory(items)
        pages = tuple(materials(items))
        walls(53, (b"OUT1_HID", b"OUT_BLD_"), pages)
        drinks = model_directory(disc.read("BG/BG_ITEM.PLM"))
        drink_pages = (0, material_page("TIM/BG_ETC.TIM"))
        overlay = disc.read("VIN/MAP0_S01.BIN")
        poses = []
        for address in (0x800de12c, 0x800de140):
            x, y, z, pitch, yaw, _ = struct.unpack_from("<3i3h", overlay, address-0x800c9578)
            poses.append((drinks[b"DRINK_NE"], drink_pages, (x, y, z), pitch, yaw))
        for name, location, pitch, yaw in (
                (b"KNIFE_HI", (5.09, -1.01, 274.12), 0, 32),
                (b"FLASH_HI", (5.18, -1.0, 267.28), -3, 111),
                (b"MAP_HIDE", (5.24, -1.0, 267.21), 0, 57),
                (b"RADIO_HI", (2.31, -0.6, 273.95), 0, 147)):
            poses.append((models[name], pages, tuple(int(p*4096) for p in location),
                          int(pitch*4096/360), int(yaw*4096/360)))
        # One prop per event slot, in the order stored by cafe_pickups.
        for state, (model, pages, location, pitch, yaw) in enumerate(poses, 42):
            x, y, z = (p >> 4 for p in location)
            a, b = radians(yaw*360/4096), radians(pitch*360/4096)
            c, s, t, u = cos(a), sin(a), cos(b), sin(b)
            rot = tuple(round(4096*k) for k in (c, s*u, s*t, 0, t, -u, -s, c*u, c*t))
            pivots[state] = (2*(x-origin[0]), -2*y, 2*(origin[1]-z))
            append_model(groups, model, pages, cluts, (*rot, x, y, z), (-origin[0], 0, -origin[1]),
                         state=state, lit=lit)

    if room == 81:
        # MAP0_S00 WorldObjects_Add draws two meshes on one inclined axle.
        _, models, materials = chunks[coordinates.index((-7, 6))]
        x, y, z = (int(p*4096) >> 4 for p in (-268.32, -0.44, 245.72))
        pivots[WHEELCHAIR_BATCH] = (2*(x-origin[0]), -2*y, 2*(origin[1]-z))
        pose = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096, x, y, z)
        for name in (b"WHEEL1_H", b"WHEEL2_H"):
            append_model(groups, models[name], materials, cluts, pose, (-origin[0], 0, -origin[1]),
                         state=WHEELCHAIR_BATCH, lit=lit)

    if room in (55, 56, 57):
        # Map_WorldObjectsInit places the same save pad in these interiors.
        pad = model_directory(disc.read("BG/BG_ITEM.PLM"))[b"PAD_NEAR"]
        atlas = material_page("TIM/BG_ETC.TIM")
        position, rotation = {
            55: ((116.3013, -0.905, 299.1139), 84.56),
            56: ((18.3345, -0.9102, 14.1985), 10.5),
            57: ((-44.234, -3.453, 345.2), 180.0),
        }[room]
        angle = radians(rotation)
        c, s = round(4096*cos(angle)), round(4096*sin(angle))
        x, y, z = (int(p*4096) >> 4 for p in position)
        append_model(groups, pad, (0, atlas), cluts, (c, 0, s, 0, 4096, 0, -s, 0, c, x, y, z),
                     (-origin[0], 0, -origin[1]), lit=lit)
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
            pivots[state] = (2*(x-origin[0]), -2*y, 2*(origin[1]-z))
            append_model(groups, models[name], materials, cluts, (c, 0, s, 0, 4096, 0, -s, 0, c, x, y, z),
                         (-origin[0], 0, -origin[1]), state=state, lit=lit)

    if room == 57 or (5, -3) in coordinates:
        # MAP2_S00 draws the same moving mesh beyond both control room
        # windows and at the outdoor bank. Bake at zero angle.
        bridge = disc.read("BG/THR05FD.IPD")
        start, = struct.unpack_from("<I", bridge, 4)
        model_data = bridge[start:]
        models, pages = model_directory(model_data), tuple(materials(model_data))
        x, z = (-35, 360) if room == 57 else (205, -80)
        pose = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096, x*256, 0, z*256)
        pivots[DRAWBRIDGE_SPAN_BATCH] = (2*(pose[9]-origin[0]), 0, 2*(origin[1]-pose[11]))
        for name in (b"AXIS1_HI", b"AXIS2_BA"):
            append_model(groups, models[name], pages, cluts, pose, (-origin[0], 0, -origin[1]),
                         state=DRAWBRIDGE_SPAN_BATCH, lit=lit)

    if len(floors) > 1:
        edges = list(tile_seam_walls(edges, seams, floors))
    # Keep the collision perimeter until an overlapping sector is loaded.
    dx, dz = width//2, depth//2
    for ax, az, bx, bz, tx, tz in ((-dx, -dz, -dx, dz, 0, -4096),
                                   (dx, dz, dx, -dz, 0, 4096),
                                   (-dx, dz, dx, dz, -4096, 0),
                                   (dx, -dz, -dx, -dz, 4096, 0)):
        edges.append((ax, az, bx, bz, tx, tz, -8192, -8192))

    if junction:
        # Keep the full collision of all four IPDs across a corner. The
        # DSi can display the central 20 m square plus the 16 m view
        # without dropping any material or exceeding the page budget.
        dx = dz = 10*256
        reach = (10+16)*512  # Geometry uses local Q9 coordinates.
        for key in list(groups):
            groups[key] = [quad for quad in groups[key]
                           if all(min(v[axis] for v in quad) <= reach and
                                  max(v[axis] for v in quad) >= -reach for axis in (0, 2))]
            if not groups[key]:
                del groups[key]

    resize_texture_pages(groups, textures)
    groups = normalize_cutouts(groups, textures, cluts)
    resident = {key[0] for key in groups}
    while len(resident) > LIMITS["RoomPageLimit"] or sum(len(textures[i]) for i in resident) > TEXTURE_CAPACITY:
        groups = compact_pages(groups, textures, cluts)
        resident = {key[0] for key in groups}
    used = defaultdict(set)
    for page, row, _, _ in groups:
        used[page].add(row)
    # Harry occupies part of slot 0. Fill it with whole pages and map the
    # remaining pages into the dedicated slot 1 bank.
    # Dahlia's skin and the two inspection models share the end of bank D.
    capacity0, capacity1 = LIMITS["SceneBankC"], bank_d_bytes(room)
    slot0 = next((p for k in range(len(used), 0, -1) for p in combinations(sorted(used), k)
                  if sum(len(textures[i]) for i in p) <= capacity0 and
                  sum(len(textures[i]) for i in used if i not in p) <= capacity1), None)
    if not slot0 or len(used) > LIMITS["RoomPageLimit"]:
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
    if len(palette) > LIMITS["ScenePaletteRows"]*LIMITS["PaletteRowBytes"]:
        raise ValueError(f"Old Town scenery palettes overlap Harry at {coordinates}")

    if len(groups) > LIMITS["RoomBatchLimit"] or 4*sum(map(len, groups.values())) > LIMITS["StreetVertexLimit"]:
        raise ValueError(f"Old Town geometry exceeds the renderer limits at {coordinates}")
    local, props = prop_table(pivots, TOWN_PROPS)
    geometry = (shaded_geometry if lit else packed_geometry)(groups, page_map, row_map, local)
    flags = ROOM_EDGE_HEIGHTS | (ROOM_NORMALS if lit else 0)
    height_cylinders = room == 57 or (4, -3) in coordinates
    if height_cylinders:
        flags |= HEIGHT_CYLINDERS
    result = bytearray()
    if any(abs(v) > LIMITS["StreetExtentQ8"] for edge in edges for v in edge[:4]):
        raise ValueError(f"Old Town collision out of range at {coordinates}")
    walls = b"".join(struct.pack("<8h", *edge) for edge in edges)
    if (5, -3) in coordinates:
        # MAP2_S00 enables group 3 until event 166 lowers the bridge.
        result.extend(edge_stream(walls, 16, RAISED_SPAN, controlled_edges(bridge, origin, 3)))
    else:
        result.extend(edge_stream(walls, 16))
    if len(cylinders) > LIMITS["CollisionCylinderLimit"]:
        raise ValueError(f"Old Town cylinder capacity exceeded at {coordinates}")
    result.extend(struct.pack("<H", len(cylinders)))
    result.extend(b"".join(struct.pack("<4h", *cyl) if height_cylinders else struct.pack("<3h", *cyl[:3])
                           for cyl in cylinders))
    result.extend(struct.pack("<H", len(floors)))
    for offset, planes, samples in floors:
        result.extend(struct.pack("<2hH", *offset, len(planes)))
        result.extend(b"".join(struct.pack("<5h", rx, y, rz, sx, sz) for rx, y, rz, _, sx, sz in planes))
        # s_CollisionPlane.floorType controls Player_FootstepSfxGet pitch.
        result.extend(bytes(flags & 31 for _, _, _, flags, _, _ in planes))
        result.extend(samples)
    bounds = (origin[0]-dx, origin[1]-dz, origin[0]+dx, origin[1]+dz)
    split = len(slot0) if len(slot0) < len(pages) else 0
    return bounds, encode(room, flags, split, origin, pages, len(groups), texture, palette,
                          result, b"", props, geometry, sector=True)


def old_town(disc, room, coordinates, *, prefix="THR", scenery=None, lit=False, replacements=None, objects=None):
    external = disc.read("BG/THR_GLB.PLM") if prefix == "THR" else None
    models = model_directory(external) if external else {}
    # WorldMap_ChunkLoad samples neighboring exterior IPDs. Where all
    # four links exist, provide the collision and scenery for crossing
    # both seams in a single swap, even on a diagonal.
    pairs = {tuple(pair) for pair in coordinates if len(pair) == 2}
    junctions = []
    for a, b in sorted(pairs):
        if b != (a[0], a[1]+1):
            continue
        c, d = (a[0]+1, a[1]), (b[0]+1, b[1])
        if (a, c) in pairs and (b, d) in pairs and (c, d) in pairs:
            junctions.append((a, b, c, d))
    def neighbors(tiles):
        # A pair can cover the entire forward view but end directly
        # beside Harry. Draw the adjoining road along both long edges
        # wherever the overlay has a crossing. A junction already has
        # a full 16 m margin. Explicit scenery includes the ground.
        if len(tiles) != 2 or scenery or prefix != "THR":
            return ()
        a, b = tiles
        stepX, stepZ = b[1]-a[1], b[0]-a[0]
        result = []
        for x, z in tiles:
            for side in (-1, 1):
                other = x+side*stepX, z+side*stepZ
                if tuple(sorted(((x, z), other))) in pairs:
                    result.append(other)
        return result

    sectors = [street_sector(disc, room, prefix, tiles, external, models,
                             scenery.get(tuple(tiles), ()) if scenery else (), lit=lit, replacements=replacements,
                             objects=objects, road_edges=neighbors(tiles))
               for tiles in (*coordinates, *junctions)]
    # Keep every payload on a FAT sector boundary, including the last
    # short page. Check only the payload, never its trailing padding.
    entry = struct.Struct("<4i3I")
    directory = bytearray(struct.pack("<4sI", b"SHS2", len(sectors)))
    payload = bytearray()
    first = (len(directory) + len(sectors)*entry.size + 511) & ~511
    for bounds, data in sectors:
        if len(data) > LIMITS["SectorByteLimit"]:
            raise ValueError(f"Old Town sector exceeds the streaming buffer at {bounds}")
        directory.extend(entry.pack(*(16*v for v in bounds), first+len(payload), len(data),
                                    zlib.adler32(data)))
        payload.extend(data)
        payload.extend(bytes(-len(data) % 512))
    return directory.ljust(first, b"\0") + payload



def school_street(disc, body, *, night=False):
    # Connected THR floor edges west of the cut, starting at MAP2_S00
    # point 27. Each row lists the left and bottom ends of X and Z seams.
    # The southern continuation through Gordon's house is a separate
    # street network, only used after MAP1_S06.
    west = {
        -6: ([-7, -6], [-7, -6, -5]),
        -5: ([-8, -7, -6], [-7, -6, -5]),
        -4: ([-7], [-7, -6]),
        **{z: ([-7, -6], [-7, -6, -5]) for z in (-3, -2, -1, 0, 2)},
         1: ([-7], [-7, -6, -5]),
         3: ([-7, -6], []),
    }
    pairs = [] if night else [tuple(sorted(pair)) for pair in pairwise(OLD_TOWN_ROUTE)]
    # THR floor seams on the Cafe side of Levin Street. Keep the two
    # street networks separate across the collapse. Each row lists the
    # westernmost or southernmost chunk of every traversable seam.
    east = {
        -2: ([-4], [-4, -3]),
        -1: (range(-4, 3), range(-4, 4)),
         0: (range(-4, 3), [-4, -3, -1, 0, 1, 2, 3]),
         1: ([-4, -1, 2], range(-4, 4)),
         2: (range(-4, 4), range(-4, 5)),
         3: (range(-4, 4), [-1, 0]),
         4: ([-1], []),
    }
    for region in (east, west):
        for z, (horizontal, vertical) in region.items():
            pairs.extend(((x, z), (x+1, z)) for x in horizontal)
            pairs.extend(((x, z), (x, z+1)) for x in vertical)
    pairs = list(dict.fromkeys(pairs))
    # MAP2_S00 Map_WorldObjectsInit, objects 2 and 3 share flag 148.
    scraps = (
        (b"PPR1_NEA", 55, world_pose(body, (-154.56, 0, 1.78), (0, -51.7, 0))),
        (b"PPR2_NEA", 55, world_pose(body, (-154.6, 0, 2.22), (0, 74.3, 0))),
    )
    # MAP2_S00 g_WorldObject4[0,2], in the order of eclipse_keys.
    return old_town(disc, 53, pairs, lit=night, objects={
        (-4, 0): scraps,
        (4, 2): ((b"KEY_HIDE", 42, world_pose(body, (185.76, -0.59, 116.12), (0, 0, 0))),),
        (2, -1): ((b"KEY_NEAR", 43, world_pose(body, (99.4, -0.35, -33.26), (1.6, 0, 0.9))),),
    })


def dog_yard(disc, body):
    # Map_WorldObjectsInit and Map_WorldObjectsUpdate, g_WorldObject4[1].
    cell = (-5, 9)
    pose = world_pose(body, (-190.42, 0, 376.63), (0, 58.5, 0))
    return old_town(disc, 87, [(cell,)], lit=True, objects={cell: ((b"KEY_NEAR", 42, pose),)})


def sketchbook_alley(disc, body):
    # MAP2_S00 Map_WorldObjectsInit and the (-5,7) WorldObjects_Add case.
    cell = (-5, 7)
    objects = (
        (b"SKB2_NEA", 54, world_pose(body, (-186.68, -0.483, 300.829), (4.1, -74.05, -9.5))),
        (b"IRONPIPE", 42, world_pose(body, (-187.591, -0.093, 300.271), (4.4, 36.8, 2.9))),
    )
    return old_town(disc, 85, [(cell,)], lit=True, objects={cell: objects})


def levin_yard(disc, body):
    # Map_WorldObjectsUpdate, HealthDrink8 and HealthDrink9.
    cell = (3, 9)
    data = disc.read("VIN/MAP2_S00.BIN")
    drinks = []
    for i, slot in enumerate((21, 22)):
        pose = struct.unpack_from("<3i3h", data, 0x800f1a28-0x800c9578+20*slot)
        if (pose[0]//(40*4096), pose[2]//(40*4096)) != cell:
            raise ValueError("unexpected back yard pickup position")
        drinks.append((b"DRINK_NE", 42+i, world_fixed_pose(body, pose[:3], pose[3:])))
    return old_town(disc, 88, [(cell,)], lit=True, objects={cell: drinks})


def levin_house(disc, body):
    # MAP2_S00 Map_WorldObjectsInit, Map_WorldObjectsUpdate and USA
    # g_CommonWorldObjectPoses (0x800F1A28). Keep the original Q12 angles.
    objects = defaultdict(list)
    # D_800F570C is the save pad on the table by points 107 and 108.
    pad = world_pose(body, (117.681641, -1.01, 216.263), (0, 193.51, 0))
    objects[2, 5].append((b"PAD_NEAR", 0, pad))
    for i, (name, y) in enumerate(((b"JO0A_HID", -0.81), (b"JO0B_HID", -0.57), (b"JO0C_HID", -0.32))):
        objects[2, 5].append((name, 56+i, world_pose(body, (111.94, y, 216.25), (0, 0, 0))))
    data = disc.read("VIN/MAP2_S00.BIN")
    for i, (slot, name) in enumerate(((6, b"DRINK_NE"), (7, b"BULLET_N"), (8, b"BULLET_N"), (31, b"AIDKIT_N"))):
        pose = struct.unpack_from("<3i3h", data, 0x800f1a28-0x800c9578+20*slot)
        cell = (pose[0]//(40*4096), pose[2]//(40*4096))
        if cell not in ((2, 5), (3, 5)):
            raise ValueError("unexpected Levin Street pickup position")
        objects[cell].append((name, 42+i, world_fixed_pose(body, pose[:3], pose[3:])))
    return old_town(disc, 86, (((2, 5), (3, 5)),), lit=True, objects=objects)


def gordon_yard(disc):
    return old_town(disc, 54, (((1, 9),),), lit=True)


def gordon_house(disc):
    return old_town(disc, 55, (((2, 7), (3, 7)),))


def balkan_church(disc):
    return old_town(disc, 56, (((0, 0),),), prefix="ER")


def bridge_control(disc):
    return old_town(disc, 57, (((-2, 8),),))


def collision_ceilings(overlay):
    """MAP2_S00 s_MapOverlayHdr.collisionTriggers, including the four-byte load prefix."""
    regions = []
    for value in struct.unpack_from("<200I", overlay, 0xD30):
        if value & 1:
            break
        x, z = (((value >> shift & 1023) ^ 512)-512 for shift in (1, 11))
        width, depth = value >> 21 & 15, value >> 25 & 15
        if not width or not depth:
            raise ValueError("empty Old Town ceiling region")
        regions.append((x, z, width, depth, -6144-2048*(value >> 29)))
    if len(regions) != 176 or value != 1:
        raise ValueError("unexpected Old Town ceiling list")
    # A maximum overlap occurs at two lower bounds of the expanded regions.
    for left in {r[0] for r in regions}:
        column = [r for r in regions if r[0] <= left <= r[0]+r[2]+32]
        if len(column) > 20 and any(sum(z <= top <= z+d+32 for _, z, _, d, _ in column) > 20
                                    for top in {r[1] for r in column}):
            raise ValueError("too many nearby ceiling triggers")
    return struct.pack("<H", len(regions)) + b"".join(struct.pack("<hhBBh", *r) for r in regions)
