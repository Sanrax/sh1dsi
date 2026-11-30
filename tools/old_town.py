"""Extract the MAP2_S00 sector around the front of Midwich."""
from collections import defaultdict
from math import isqrt
import struct

from room import ROOM_EDGE_HEIGHTS, model_directory

ORIGIN = (-280 * 256, -180 * 256)
CHUNK_SIZE = 40 * 256
FLOOR_STEP = 64


def plane_height(plane, x, z):
    rx, y, rz, _, sx, sz = plane
    return y + ((sx * (x-rx)) >> 12) + ((sz * (z-rz)) >> 12)


def chunk_collision(ipd, edges, cylinders):
    data = memoryview(ipd)[0x54:]
    x, z, nv, ns, ne, nc, vp, sp, ep, cp, size, w, h, ap, _, _, hp, up = struct.unpack_from(
        "<ii4B4IH2BI2H2I", data
    )
    if (size, w, h, z) != (512, 20, 20, -200*256) or x not in (-320*256, -280*256):
        raise ValueError("unexpected Old Town collision grid")
    vertices = [struct.unpack_from("<3h", data, vp+6*i) for i in range(nv)]
    planes = [struct.unpack_from("<3hH2h", data, sp+12*i) for i in range(ns)]
    splits = []
    ox, oz = x-ORIGIN[0], z-ORIGIN[1]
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
        if flags not in (1, 8) or radius <= 0:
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
    return planes, samples


def append_model(groups, model, materials, palettes, pose, offset):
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
                if 0 in clut and clut[0] != 0:
                    raise ValueError("unexpected Old Town texture key")
                flags = (2 if 0 in clut else 0) | (face[7] >> 7 if any(c & 0x8000 for c in clut) else 0)
            quad = []
            for corner in (0, 1, 3, 2):
                index = face[12+corner]-base
                if not 0 <= index < nverts:
                    raise ValueError("invalid Old Town vertex")
                uv = (0, 4, 8, 10)[corner]
                quad.append((*vertices[index], *face[uv:uv+2]))
            groups[page, row, flags].append(quad)


def school_street(disc):
    pages, cluts, textures, names = [], [], [], {}
    groups = defaultdict(list)
    edges, cylinders, floors = [], [], []

    def materials(model_data):
        start, = struct.unpack_from("<I", model_data, 4)
        for i in range(model_data[3]):
            name = model_data[start+24*i:start+24*i+8].rstrip(b"\0").decode("ascii")
            if name not in names:
                tim = disc.read(f"BG/{name}.TIM")
                magic, flags, length, _, _, colors, rows = struct.unpack_from("<III4H", tim)
                size, _, _, words, height = struct.unpack_from("<I4H", tim, 8+length)
                if (magic, flags, colors, height) != (16, 8, 16, 256) or words not in (32, 64):
                    raise ValueError(f"unexpected Old Town texture layout for {name}")
                names[name] = len(pages)
                pages.append((sum(map(len, textures)), words*4, sum(map(len, cluts)), rows))
                cluts.append(list(struct.iter_unpack("<16H", tim[20:20+32*rows])))
                textures.append(tim[20+length:8+length+size])
            yield names[name]

    external = disc.read("BG/THR_GLB.PLM")
    external_models = model_directory(external)
    # Load both local material lists first so bank C fills before bank D.
    chunks = []
    for cx in (0xf8, 0xf9):
        data = disc.read(f"BG/THR{cx:02X}FB.IPD")
        if data[:4] != bytes((20, 0, cx, 0xfb)):
            raise ValueError("unexpected Old Town chunk")
        lm, = struct.unpack_from("<I", data, 4)
        chunks.append((data, model_directory(data[lm:]), tuple(materials(data[lm:]))))
    external_materials = tuple(materials(external))
    for data, local, local_materials in chunks:
        x, z = struct.unpack_from("<ii", data, 0x54)
        offset = (x-ORIGIN[0], 0, z-ORIGIN[1])
        floors.append(chunk_collision(data, edges, cylinders))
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

    # The surrounding chunks are outside this initial sector.
    for ax, az, bx, bz, tx, tz in ((-40, -20, -40, 20, 0, -4096),
                                   (40, 20, 40, -20, 0, 4096),
                                   (-40, 20, 40, 20, -4096, 0),
                                   (40, -20, -40, -20, 4096, 0)):
        edges.append((ax*256, az*256, bx*256, bz*256, tx, tz, -8192, -8192))
    geometry = bytearray()
    for (page, row, flags), quads in sorted(groups.items(), key=lambda item: (item[0][2] & 1, item[0])):
        # Adjacent faces share the runtime frustum test.
        def tile(quad):
            x = sum(vertex[0] for vertex in quad)//8192
            z = sum(vertex[2] for vertex in quad)//8192
            return z, x

        geometry.extend(struct.pack("<4BI", 0, page, row, flags, len(quads)))
        for quad in sorted(quads, key=tile):
            for vertex in quad:
                geometry.extend(struct.pack("<3h2B", *vertex))

    # THR0003F appears in the global model list but none of this sector's
    # instances use it. Keep it out of texture VRAM and Harry's CLUT range.
    if any(page == len(pages)-1 for page, _, _ in groups):
        raise ValueError("unexpected Old Town global texture")
    pages.pop()
    cluts.pop()
    textures.pop()
    palette = b"".join(struct.pack("<16H", *p) for rows in cluts for p in rows)
    textures = b"".join(textures)
    result = bytearray(struct.pack("<4sHHII", b"SHMB", len(pages), len(groups), len(textures), len(palette)))
    result.extend(struct.pack("<BBHii", 53, ROOM_EDGE_HEIGHTS, 3, *ORIGIN))
    result.extend(b"".join(struct.pack("<IHHI", *p) for p in pages))
    result.extend(textures)
    result.extend(palette)
    result.extend(struct.pack("<H", len(edges)))
    result.extend(b"".join(struct.pack("<8h", *edge) for edge in edges))
    result.extend(struct.pack("<H", len(cylinders)))
    result.extend(b"".join(struct.pack("<3h", *cyl) for cyl in cylinders))
    for planes, samples in floors:
        result.extend(struct.pack("<H", len(planes)))
        result.extend(b"".join(struct.pack("<5h", rx, y, rz, sx, sz) for rx, y, rz, _, sx, sz in planes))
        result.extend(samples)
    return result + geometry
