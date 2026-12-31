"""Prepare USA school pickup models and top-screen dialogs from the disc."""
import re
import struct

from notebook import font_advance


def prompt_data(disc, number, *, first_floor=False, choices=True, map_bearings=False, subtitle=False,
                otherworld=False, rooftop=False, boiler_return=False, old_town=False, church=False, map_name=None):
    scene = 6 if boiler_return else 3 if rooftop else 2 if subtitle or otherworld else 0 if first_floor else 1
    if map_name is None:
        map_name = "MAP2_S01" if church else "MAP2_S00" if old_town else f"MAP1_S{scene:02d}"
    overlay = disc.read(f"VIN/{map_name}.BIN")
    # The USA image includes one word before s_MapOverlayHdr.mapMessages at +0x30.
    table, = struct.unpack_from("<I", overlay, 0x34)
    base = 0x800c9578

    def message(number):
        index = table-base+4*number
        if not 0 <= index <= len(overlay)-4:
            raise ValueError(f"invalid message table in {map_name}")
        address, = struct.unpack_from("<I", overlay, index)
        offset = address-base
        if not 0 <= offset < len(overlay):
            raise ValueError(f"invalid message {number} in {map_name}")
        return overlay[offset:overlay.index(0, offset)].decode("ascii")

    font = disc.read("1ST/FONT16.TIM")
    image = 8 + struct.unpack_from("<I", font, 8)[0]
    if struct.unpack_from("<I4H", font, image) != (8204, 0, 0, 256, 16):
        raise ValueError("unexpected map font")
    palette = font[20:52]
    bitmap = font[image+12:image+8204]

    def glyph(c):
        idx = ord(c)-39
        if not 0 <= idx < 84:
            raise ValueError("unsupported prompt glyph")
        base_x = (idx//21)*256 + (idx%21)*12
        return [[(bitmap[512*y+(base_x+x)//2] >> (4*(x%2))) & 15
                 for x in range(12)] for y in range(16)]

    def advance(c, mask):
        # These font bearings consume the last ink column without an extra
        # gap in FONT_12X16_GLYPH_WIDTHS for the USA pickup dialog.
        ink_width = 1 + max(i for line in mask for i, p in enumerate(line) if p)
        if map_bearings:
            return font_advance(c, ink_width)
        if c == "I":
            return ink_width + 2
        return ink_width + (c not in "HTYNakvu'")

    # Keep the draw order for text rollout. Ink groups 2 and 3 let the
    # native selection flash by changing only their LCD palette entries.
    commands = []
    widths = []
    x = row = color = 0
    text = message(number)
    middle = page = False
    instant = False
    if subtitle:
        text = re.sub(r"~J[012]\([0-9.]+\)", "", text)
        # USA Gfx_MapMsg_StringDraw handles ~D before the first glyph.
        # Keep this per page, including silent dialogue (Cafe message 43).
        instant = text.lstrip().startswith("~D")
        if instant:
            text = text.lstrip()[2:]
        if "~D" in text:
            raise ValueError(f"unexpected mid-line display command in {map_name} message {number}")
    for token in re.findall(r"~[A-Z][0-9]?|[^\s]", text):
        if token == "~N":
            widths.append(x)
            x = 0
            row += 1
        elif token == "~H":
            continue
        elif token == "~M":
            middle = True
        elif token == "~L4":
            page = True
        elif token in ("~C2", "~C5"):
            color = 1
        elif token == "~C3" and not choices:
            color = 2
        elif token == "~C7":
            color = 0
        elif token in ("~S4", "~E"):
            break
        elif token == "_":
            x += 6
        else:
            # Gfx_MapMsg_StringDraw maps these punctuation marks to atlas slots.
            token = {"!": chr(92), "&": "^"}.get(token, token)
            mask = glyph(token)
            commands.append((x, row, color, mask))
            x += advance(token, mask)
    widths.append(x)
    # MAP_MSG_CODE_LINE_POSITION 4 centres up to nine lines vertically.
    top = 44 + 8*(9-len(widths)) if page else 196-16*row
    commands = [(160-(widths[r] if middle else max(widths))//2+x, top+16*r, ink, mask)
                for x,r,ink,mask in commands]
    prompt_length = len(commands)
    for option in ((0, 1) if choices else ()):
        x = 32
        for c in message(option):
            mask = glyph(c)
            commands.append((x, 106+16*option, 2+option, mask))
            x += advance(c, mask)

    output = bytearray(struct.pack("<HH", len(commands), prompt_length)+palette)
    for index, (x,y,ink,mask) in enumerate(commands):
        # Sample glyphs on the same 4:3 pixel grid as the PS1 backgrounds.
        left, top = (4*x)//5, (4*y)//5
        output.extend(struct.pack("4B", left, top, ink, instant and index == 0))
        for v in range(14):
            y0 = 5*(top+v)-4*y
            for u in range(11):
                x0 = 5*(left+u)-4*x
                # Four subpixels cover a source pixel and five cover an
                # output pixel. Average coverage so thin strokes survive.
                level = 0
                for sy in range(max(0, y0//4), min(16, (y0+8)//4)):
                    height = min(y0+5, 4*sy+4)-max(y0, 4*sy)
                    for sx in range(max(0, x0//4), min(12, (x0+8)//4)):
                        width = min(x0+5, 4*sx+4)-max(x0, 4*sx)
                        level += width*height*mask[sy][sx]
                output.append((level+12)//25)
    return output


def model_corners(tmd, counts, material, first_row, row_offset, *, u_offset=0):
    from room_format import LIMITS

    magic, flags, objects, vp, nv, np, nn, pp, faces, scale = struct.unpack_from("<10I", tmd)
    if (magic, flags, objects, scale) != (65, 0, 1, 0) or (nv, nn, faces) != counts or 3*faces > LIMITS["PickupCornerLimit"]:
        raise ValueError("unexpected pickup TMD")
    data = bytearray()
    for i in range(faces):
        p = 12+pp+28*i
        if tmd[p:p+4] != bytes((9,6,0,0x34)):
            raise ValueError("unsupported pickup primitive")
        for j in range(3):
            u,v,attr = struct.unpack_from("<BBH", tmd, p+4+4*j)
            n,k = struct.unpack_from("<HH", tmd, p+16+4*j)
            if (not 0 <= u-u_offset < 64 or not first_row <= v < first_row+64 or k >= nv or n >= nn or
                    (j < 2 and attr != material[j])):
                raise ValueError("invalid pickup material or index")
            x,y,z = struct.unpack_from("<3h", tmd, 12+vp+8*k)
            nx,ny,nz = struct.unpack_from("<3h", tmd, 12+np+8*n)
            # Map PS1 view coordinates into the DS camera basis.
            normal = sum((max(-512,min(511,c//8)) & 1023) << (10*axis)
                         for axis,c in enumerate((nx,-ny,-nz)))
            data.extend(struct.pack("<3hBBI", x,-y,-z,u-u_offset,v-row_offset,normal))
    return data


def key_item_column(tmd, clut):
    # The CLUT grid gives a nominal tile. UNQ44 spans U=129..192,
    # including a texel across the 64-pixel boundary. Keep every UV.
    offset, count = struct.unpack_from("<II", tmd, 28)
    if not count or 12+offset+28*count > len(tmd):
        raise ValueError("invalid key model primitives")
    last = max(tmd[16+offset+28*i+4*j] for i in range(count) for j in range(3))
    return max(clut//4*64, last-63)


def key_item_tile(disc, first_row, clut, *, column=0, town=False):
    # GameFs_MapItemsTextureLoad selects TIM02 for MAP1_S06 and MAP2_S00/S01.
    tim = disc.read("ITEM/TIM02.TIM" if town else "ITEM/TIM01.TIM")
    image = 8 + struct.unpack_from("<I", tim, 8)[0]
    if struct.unpack_from("<I4H", tim, image) != (32780, 896 if town else 0, 0, 64, 256):
        raise ValueError("unexpected key item texture")
    if not 0 <= column <= 192 or not 0 <= first_row <= 192:
        raise ValueError("key tile outside TIM")
    pixels = bytearray()
    for y in range(first_row, first_row+64):
        start = image+12+y*128+column//2
        if column & 1:
            pixels.extend((tim[i] >> 4) | ((tim[i+1] & 15) << 4) for i in range(start, start+32))
        else:
            pixels.extend(tim[start:start+32])
    pixels = bytes(pixels)
    return pixels, tim[20+clut*32:20+(clut+1)*32]


# Event_ItemTake and MapEvent_CommonItemTake in the USA overlays. Each
# entry names its event index, inventory reward, quantity, inspection model
# and CLUT within the shared atlas. The two shell boxes reuse one model.
PICKUPS = {
    "Silver": ("MAP1_S01", [(5, 98, 1, 0, 0)]),
    "Medicine": ("MAP1_S00", [(3, 32, 1, 0, 1), (4, 33, 1, 1, 0)]),
    "Chemical": ("MAP1_S01", [(15, 96, 1, 0, 0)]),
    "Statue": ("MAP1_S01", [(10, 97, 1, 0, 0)]),
    "Lobby": ("MAP1_S02", [(3, 33, 1, 0, 0), (4, 192, 15, 1, 1)]),
    "Card": ("MAP1_S02", [((28, 29), 85, 1, 0, 0)]),
    "Ball": ("MAP1_S02", [((24, 25), 99, 1, 0, 0)]),
    "Drain": ("MAP1_S02", [(13, 70, 1, 0, 0)]),
    "Locker": ("MAP1_S03", [(94, 69, 1, 0, 0)]),
    "Ammunition": ("MAP1_S02", [(0, 34, 1, 0, 0), (1, 194, 6, 1, 1), (2, 194, 6, 1, 1)]),
    "Shotgun": ("MAP1_S02", [(23, 162, 1, 0, 0)]),
    "Gordon": ("MAP1_S06", [(3, 71, 1, 0, 0)]),
    "Altar": ("MAP2_S01", [(3, 100, 1, 0, 0), (4, 72, 1, 1, 1)]),
}


def pickup_entries(disc, name, items, models, *, motion=0):
    from room import map_events, map_point_tables
    from room_format import LIMITS

    data, base, count, events = map_point_tables(disc, name)
    rows = list(map_events(data, events, name))
    if not 0 < models <= len(items) <= LIMITS["RoomPickupLimit"]:
        raise ValueError(f"{name} exceeds pickup capacity")
    if {row[3] for row in items} != set(range(models)):
        raise ValueError(f"invalid pickup model references in {name}")
    result = bytearray(struct.pack("<4sHH", b"SHP5", len(items), models))
    flags = set()
    previous = -1
    for indices, item, amount, model, palette, page in items:
        points = []
        indices = indices if isinstance(indices, tuple) else (indices,)
        if (not indices or indices[0] <= previous or indices[-1] >= 256 or
                tuple(range(indices[0], indices[0]+len(indices))) != indices):
            raise ValueError(f"invalid {name} pickup event order")
        previous = indices[-1]
        for index in indices:
            trigger, point, _, action, required, flag = rows[index]
            if (trigger not in (0x22, 0x23) or point >= count or len(points) >= LIMITS["PickupPointLimit"] or
                    not 0 < flag < LIMITS["EventFlagLimit"] or required == flag or
                    required >= LIMITS["EventFlagLimit"]):
                raise ValueError(f"invalid {name} pickup {index}")
            x, _, heading, width, z = struct.unpack_from("<ihBBi", data, base+12*point)
            if trigger == 0x22:
                heading = width = 0
            elif not width:
                raise ValueError(f"empty pickup edge in {name}")
            if points and signature != (action, required, flag):
                raise ValueError(f"unrelated pickup edges in {name}")
            signature = action, required, flag
            points.append((x, z, heading, width))
        if flag in flags:
            raise ValueError(f"duplicate pickup completion flag in {name}")
        flags.add(flag)
        result.extend(struct.pack("<HH8B", required, flag, item, amount, page, model,
                                  palette, motion, len(points), indices[0]))
        for x, z, heading, width in points:
            result.extend(struct.pack("<ihBBi", x, 0, heading, width, z))
        result.extend(bytes(12*(LIMITS["PickupPointLimit"]-len(points))))
    return result


def atlas_bank(disc, kind, payload):
    name, items = PICKUPS[kind]
    count = max(row[3] for row in items)+1
    motion = {"Silver": 1, "Drain": 2, "Locker": 2, "Gordon": 2, "Shotgun": 3}.get(kind, 0)
    return pickup_entries(disc, name, [(*row, 0) for row in items], count, motion=motion) + payload


def inspection_model(*args, **kwargs):
    corners = model_corners(*args, **kwargs)
    return bytearray(struct.pack("<H", len(corners)//12)) + corners


def silver_pickup(disc):
    data = inspection_model(disc.read("ITEM/UNQ62.TMD"), (80, 108, 156), (138, 14), 128, 128)
    return atlas_bank(disc, "Silver", data + prompt_data(disc, 30)), *key_item_tile(disc, 128, 2)


def chemical_pickup(disc):
    data = inspection_model(disc.read("ITEM/UNQ60.TMD"), (96, 91, 188), (10, 14), 0, 0)
    data.extend(prompt_data(disc, 18, map_bearings=True))
    data.extend(prompt_data(disc, 19, choices=False, map_bearings=True))
    return atlas_bank(disc, "Chemical", data), *key_item_tile(disc, 0, 0)


def gold_pickup(disc):
    data = inspection_model(disc.read("ITEM/UNQ61.TMD"), (80, 108, 156), (74, 14), 64, 64)
    data.extend(prompt_data(disc, 17, map_bearings=True))
    data.extend(prompt_data(disc, 20, choices=False, map_bearings=True))
    return atlas_bank(disc, "Statue", data), *key_item_tile(disc, 64, 1)


def medical_pickups(disc):
    # TIM00 rows 0–127 and its first two CLUTs are shared with the props.
    data = bytearray()
    for name, counts, clut, first_row, message in (
            ("UNQ21", (64, 66, 124), 75, 64, 6),
            ("UNQ20", (40, 34, 76), 11, 0, 5)):
        data.extend(inspection_model(disc.read(f"ITEM/{name}.TMD"), counts, (clut, 15), first_row, 0))
        data.extend(prompt_data(disc, message, first_floor=True))
    return atlas_bank(disc, "Medicine", data)

def picture_card(disc):
    model = inspection_model(disc.read("ITEM/UNQ55.TMD"), (8, 2, 4), (458, 14), 192, 192, u_offset=64)
    model.extend(prompt_data(disc, 29, map_bearings=True, otherworld=True))
    model.extend(prompt_data(disc, 45, choices=False, map_bearings=True, otherworld=True))
    return atlas_bank(disc, "Card", model), *key_item_tile(disc, 192, 7, column=64)


def rubber_ball(disc):
    model = inspection_model(disc.read("ITEM/UNQ63.TMD"), (178, 178, 352), (202, 14), 192, 192)
    model.extend(prompt_data(disc, 37, map_bearings=True, otherworld=True))
    return atlas_bank(disc, "Ball", model), *key_item_tile(disc, 192, 3)


def classroom_key(disc):
    model = inspection_model(disc.read("ITEM/UNQ46.TMD"), (124, 117, 248), (330, 14), 64, 64, u_offset=64)
    model.extend(prompt_data(disc, 51, map_bearings=True, otherworld=True))
    return atlas_bank(disc, "Drain", model), *key_item_tile(disc, 64, 5, column=64)


def library_reserve_key(disc):
    model = inspection_model(disc.read("ITEM/UNQ45.TMD"), (90, 67, 180), (266, 14), 0, 0, u_offset=64)
    model.extend(prompt_data(disc, 44, map_bearings=True, rooftop=True))
    return atlas_bank(disc, "Locker", model), *key_item_tile(disc, 0, 4, column=64)


def gordon_key(disc):
    model = inspection_model(disc.read("ITEM/UNQ47.TMD"), (106, 145, 212), (394, 14), 128, 128, u_offset=64)
    model.extend(prompt_data(disc, 18, map_bearings=True, boiler_return=True))
    return atlas_bank(disc, "Gordon", model), *key_item_tile(disc, 128, 6, column=64, town=True)


def church_pickups(disc):
    tiles, palettes, items = bytearray(), bytearray(), bytearray()
    for name, counts, material, x, y, message in (
        ("UNQ64", (48, 48, 92), 970, 192, 192, 35),
        ("UNQ48", (60, 48, 120), 10, 0, 0, 36),
    ):
        texture, palette = key_item_tile(disc, y, material >> 6, column=x, town=True)
        tiles.extend(texture)
        palettes.extend(palette)
        items.extend(inspection_model(disc.read(f"ITEM/{name}.TMD"), counts, (material, 14), y, y, u_offset=x))
        items.extend(prompt_data(disc, message, map_bearings=True, church=True))
    return b"SHC2" + tiles + palettes + atlas_bank(disc, "Altar", items)


def lobby_pickups(disc):
    kit = inspection_model(disc.read("ITEM/UNQ20.TMD"), (40, 34, 76), (11, 15), 0, 0)
    bullets = inspection_model(disc.read("ITEM/UNQC0.TMD"), (24, 21, 44), (779, 15), 0, -64, u_offset=192)
    return atlas_bank(disc, "Lobby", (kit + prompt_data(disc, 5, otherworld=True) +
            bullets + prompt_data(disc, 8, otherworld=True)))


def tim00_tile(disc, column, first_row, clut):
    tim = disc.read("ITEM/TIM00.TIM")
    image = 8 + struct.unpack_from("<I", tim, 8)[0]
    if struct.unpack_from("<I4H", tim, image) != (32780, 960, 0, 64, 256):
        raise ValueError("unexpected supply atlas")
    pixels = b"".join(tim[image+12+y*128+column//2:image+44+y*128+column//2]
                      for y in range(first_row, first_row+64))
    return pixels, tim[20+clut*32:20+(clut+1)*32]


def basement_pickups(disc):
    ampoule = inspection_model(disc.read("ITEM/UNQ22.TMD"), (65, 66, 126), (139, 15), 128, 128)
    shells = inspection_model(disc.read("ITEM/UNQC2.TMD"), (48, 51, 92), (907, 15), 128, 64, u_offset=192)
    return atlas_bank(disc, "Ammunition", (ampoule + prompt_data(disc, 7, map_bearings=True, otherworld=True) +
            shells + prompt_data(disc, 9, map_bearings=True, otherworld=True)))


def restroom_shotgun(disc):
    model = inspection_model(disc.read("ITEM/UNQA2.TMD"), (80, 84, 160), (651, 15), 128, 128, u_offset=128)
    return atlas_bank(disc, "Shotgun", model + prompt_data(disc, 40, map_bearings=True, otherworld=True)), *tim00_tile(disc, 128, 128, 10)


def field_pickups(disc, name, items, *, floor=False):
    """Pack one inspection model per distinct item in event order."""
    from room_format import LIMITS

    entries, models = [], {}
    for index, model, counts, clut, message, page in items:
        # GameFs_UniqueItemModelLoad exchanges the two medicine IDs.
        reward = {0x21: 32, 0x20: 33}.get(model, model)
        if model not in models:
            tile = corners = b""
            if model:
                u, v = (clut//4)*64, (clut%4)*64
                tmd = disc.read(f"ITEM/UNQ{model:02X}.TMD")
                if model in (66, 67, 68):
                    u = key_item_column(tmd, clut)
                    pixels, palette = key_item_tile(disc, v, clut, column=u, town=True)
                    material = (10+64*clut, 14)
                else:
                    pixels, palette = tim00_tile(disc, u, v, clut)
                    material = (11+64*clut, 15)
                tile = pixels + palette
                corners = model_corners(tmd, counts, material, v, v, u_offset=u)
            prompt = prompt_data(disc, message, map_name=name, map_bearings=True)
            models[model] = struct.pack("<H", len(corners)//12) + tile + corners + prompt
        amount = 15 if reward == 192 else 1  # Event_CommonItemTake, before difficulty adjustment
        entries.append((index, reward, amount, list(models).index(model), 0, page))
    if sum(bool(model) for model in models) > LIMITS["PickupTileLimit"]:
        raise ValueError(f"{name} exceeds item texture slots")
    bank = pickup_entries(disc, name, entries, len(models), motion=2 if floor else 0)
    return bank + (town_reach(disc) if floor else b"") + b"".join(models.values())


def eclipse_keys(disc, *, yard=False):
    # MAP2_S00 callbacks 13-15. Only func_800E9A74 plays states 59/60.
    # All three Scarecrow points share callback 15 and completion flag 152.
    counts = (76, 61, 148)
    if yard:
        return field_pickups(disc, "MAP2_S00", ((60, 67, counts, 10, 29, 0),), floor=True)
    return field_pickups(disc, "MAP2_S00", (
        (59, 66, counts, 9, 28, 0),
        ((61, 62, 63), 68, counts, 11, 30, 0),
    ))


def levin_pickups(disc, *, yard=False):
    if yard:
        return field_pickups(disc, "MAP2_S00", (
            (i, 0x21, (64, 66, 124), 1, 6, 0) for i in (21, 22)
        ))
    # MAP2_S00 callback 2 dispatches by point (145-147 and 170).
    return field_pickups(disc, "MAP2_S00", (
        (6, 0x21, (64, 66, 124), 1, 6, 0),
        (7, 0xc0, (24, 21, 44), 12, 8, 0),
        (8, 0xc0, (24, 21, 44), 12, 8, 0),
        (31, 0x20, (40, 34, 76), 0, 5, 0),
    ))


def town_reach(disc):
    # The last 27 frames match the state 59/60 pair in MAP1_S06.
    motion = disc.read("ANIM/HB_M2S00.ANM")[270*156:297*156]
    if len(motion) != 27*156 or motion != disc.read("ANIM/HB_M1S06.ANM")[2*156:29*156]:
        raise ValueError("unexpected alley pickup animation")
    return motion


def alley_pickups(disc):
    # MAP2_S00 MapEvent_SteelPipeTake. Two edges and both end points
    # inspect one item, including the same cancel and retry path.
    rows = [((43, 44, 45, 46), 129, 1, 0, 0, 0)]
    entries = pickup_entries(disc, "MAP2_S00", rows, 1, motion=2)
    motion = town_reach(disc)
    tile, palette = tim00_tile(disc, 64, 64, 5)
    corners = model_corners(disc.read("ITEM/UNQ81.TMD"), (54, 50, 104), (331, 15), 64, 64, u_offset=64)
    prompt = prompt_data(disc, 15, map_bearings=True, old_town=True)
    return entries + motion + struct.pack("<H", len(corners)//12) + tile + palette + corners + prompt
