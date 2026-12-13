"""Prepare USA school pickup models and top-screen dialogs from the disc."""
import re
import struct

from notebook import font_advance


def jammed_doors(disc):
    output = bytearray(b"SHJ2")
    base = 0x800c9578
    for scene in (0, 1, 2, 3, 6):
        overlay = disc.read(f"VIN/MAP1_S{scene:02d}.BIN")
        points, callbacks, events = struct.unpack_from("<3I", overlay, 0x20)
        doors = []
        while True:
            required, done, trigger, point, flags = struct.unpack_from("<hhBB2xI", overlay, events-base)
            events += 12
            if trigger & 15 == 15:  # EventTriggerType_EndOfArray
                break
            # Button / TouchObbFacing / EventCallback 0 (MapEvent_DoorJammed).
            if trigger != 0x23 or flags & 0x1fff != 10:
                continue
            offset = 12*point
            if required or points+offset+12 > callbacks:
                raise ValueError("unexpected jammed door prerequisite or point")
            x, params, z = struct.unpack_from("<iIi", overlay, points-base+offset)
            angle, width = (params >> 16) & 255, params >> 24
            if angle % 64 or not width:
                raise ValueError("unsupported jammed door trigger")
            doors.append(struct.pack("<iiBBH", x, z, angle//64, width, done if done > 867 else 0))
        output.extend(struct.pack("<I", len(doors)))
        output.extend(b"".join(doors))
    # These school overlays use the same USA MapMsgIdx_DoorJammed text.
    output.extend(prompt_data(disc, 11, choices=False, map_bearings=True))
    return output


def prompt_data(disc, number, *, first_floor=False, choices=True, map_bearings=False, subtitle=False,
                otherworld=False, rooftop=False, boiler_return=False, old_town=False, church=False):
    scene = 6 if boiler_return else 3 if rooftop else 2 if subtitle or otherworld else 0 if first_floor else 1
    if church:
        overlay = disc.read("VIN/MAP2_S01.BIN")
        table = 0x800d02fc
    elif old_town:
        overlay = disc.read("VIN/MAP2_S00.BIN")
        table = 0x800f0f68
    else:
        overlay = disc.read(f"VIN/MAP1_S{scene:02d}.BIN")
        table = {0: 0x800dd1bc, 1: 0x800dcf5c, 2: 0x800e1854, 3: 0x800e19e0, 6: 0x800d7494}[scene]
    base = 0x800c9578

    def message(number):
        address, = struct.unpack_from("<I", overlay, table-base+4*number)
        offset = address-base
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
    if subtitle:
        text = re.sub(r"~D|~J[012]\([0-9.]+\)", "", text)
    for token in re.findall(r"~[A-Z][0-9]?|[^\s]", text):
        if token == "~N":
            widths.append(x)
            x = 0
            row += 1
        elif token == "~C2":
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
    start_x = 160-max(widths)//2
    commands = [(start_x+x, 196-16*row+16*r, ink, mask) for x,r,ink,mask in commands]
    prompt_length = len(commands)
    for option in ((0, 1) if choices else ()):
        x = 32
        for c in message(option):
            mask = glyph(c)
            commands.append((x, 106+16*option, 2+option, mask))
            x += advance(c, mask)

    output = bytearray(struct.pack("<HH", len(commands), prompt_length)+palette)
    for x,y,ink,mask in commands:
        # Sample glyphs on the same 4:3 pixel grid as the PS1 backgrounds.
        left, top = (4*x)//5, (4*y)//5
        output.extend(struct.pack("4B", left, top, ink, 0))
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
    magic, flags, objects, vp, nv, np, nn, pp, faces, scale = struct.unpack_from("<10I", tmd)
    if (magic, flags, objects, scale) != (65, 0, 1, 0) or (nv, nn, faces) != counts:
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


def key_item_tile(disc, first_row, clut, *, column=0, town=False):
    # GameFs_MapItemsTextureLoad selects TIM02 for MAP1_S06 and MAP2_S01.
    tim = disc.read("ITEM/TIM02.TIM" if town else "ITEM/TIM01.TIM")
    image = 8 + struct.unpack_from("<I", tim, 8)[0]
    if struct.unpack_from("<I4H", tim, image) != (32780, 896 if town else 0, 0, 64, 256):
        raise ValueError("unexpected key item texture")
    pixels = b"".join(tim[image+12+y*128+column//2:image+44+y*128+column//2] for y in range(first_row, first_row+64))
    return pixels, tim[20+clut*32:20+(clut+1)*32]


def silver_pickup(disc):
    data = model_corners(disc.read("ITEM/UNQ62.TMD"), (80, 108, 156), (138, 14), 128, 128)
    return data + prompt_data(disc, 30), *key_item_tile(disc, 128, 2)


def chemical_pickup(disc):
    data = model_corners(disc.read("ITEM/UNQ60.TMD"), (96, 91, 188), (10, 14), 0, 0)
    data.extend(prompt_data(disc, 18, map_bearings=True))
    data.extend(prompt_data(disc, 19, choices=False, map_bearings=True))
    return data, *key_item_tile(disc, 0, 0)


def gold_pickup(disc):
    data = model_corners(disc.read("ITEM/UNQ61.TMD"), (80, 108, 156), (74, 14), 64, 64)
    data.extend(prompt_data(disc, 17, map_bearings=True))
    data.extend(prompt_data(disc, 20, choices=False, map_bearings=True))
    return data, *key_item_tile(disc, 64, 1)


def medical_pickups(disc):
    # TIM00 rows 0–127 and its first two CLUTs are shared with the props.
    data = bytearray()
    for name, counts, clut, first_row, message in (
            ("UNQ21", (64, 66, 124), 75, 64, 6),
            ("UNQ20", (40, 34, 76), 11, 0, 5)):
        data.extend(model_corners(disc.read(f"ITEM/{name}.TMD"), counts, (clut, 15), first_row, 0))
        data.extend(prompt_data(disc, message, first_floor=True))
    return data

def picture_card(disc):
    model = model_corners(disc.read("ITEM/UNQ55.TMD"), (8, 2, 4), (458, 14), 192, 192, u_offset=64)
    model.extend(prompt_data(disc, 29, map_bearings=True, otherworld=True))
    model.extend(prompt_data(disc, 45, choices=False, map_bearings=True, otherworld=True))
    return model, *key_item_tile(disc, 192, 7, column=64)


def rubber_ball(disc):
    model = model_corners(disc.read("ITEM/UNQ63.TMD"), (178, 178, 352), (202, 14), 192, 192)
    model.extend(prompt_data(disc, 37, map_bearings=True, otherworld=True))
    return model, *key_item_tile(disc, 192, 3)


def classroom_key(disc):
    model = model_corners(disc.read("ITEM/UNQ46.TMD"), (124, 117, 248), (330, 14), 64, 64, u_offset=64)
    model.extend(prompt_data(disc, 51, map_bearings=True, otherworld=True))
    return model, *key_item_tile(disc, 64, 5, column=64)


def library_reserve_key(disc):
    model = model_corners(disc.read("ITEM/UNQ45.TMD"), (90, 67, 180), (266, 14), 0, 0, u_offset=64)
    model.extend(prompt_data(disc, 44, map_bearings=True, rooftop=True))
    return model, *key_item_tile(disc, 0, 4, column=64)


def gordon_key(disc):
    model = model_corners(disc.read("ITEM/UNQ47.TMD"), (106, 145, 212), (394, 14), 128, 128, u_offset=64)
    model.extend(prompt_data(disc, 18, map_bearings=True, boiler_return=True))
    return model, *key_item_tile(disc, 128, 6, column=64, town=True)


def church_pickups(disc):
    tiles, palettes, items = bytearray(), bytearray(), bytearray()
    for name, counts, material, x, y, message in (
        ("UNQ64", (48, 48, 92), 970, 192, 192, 35),
        ("UNQ48", (60, 48, 120), 10, 0, 0, 36),
    ):
        texture, palette = key_item_tile(disc, y, material >> 6, column=x, town=True)
        tiles.extend(texture)
        palettes.extend(palette)
        items.extend(model_corners(disc.read(f"ITEM/{name}.TMD"), counts, (material, 14), y, y, u_offset=x))
        items.extend(prompt_data(disc, message, map_bearings=True, church=True))
    return b"SHCI" + tiles + palettes + items


def lobby_pickups(disc):
    kit = model_corners(disc.read("ITEM/UNQ20.TMD"), (40, 34, 76), (11, 15), 0, 0)
    bullets = model_corners(disc.read("ITEM/UNQC0.TMD"), (24, 21, 44), (779, 15), 0, -64, u_offset=192)
    return (kit + prompt_data(disc, 5, otherworld=True) +
            bullets + prompt_data(disc, 8, otherworld=True))


def tim00_tile(disc, column, first_row, clut):
    tim = disc.read("ITEM/TIM00.TIM")
    image = 8 + struct.unpack_from("<I", tim, 8)[0]
    if struct.unpack_from("<I4H", tim, image) != (32780, 960, 0, 64, 256):
        raise ValueError("unexpected supply atlas")
    pixels = b"".join(tim[image+12+y*128+column//2:image+44+y*128+column//2]
                      for y in range(first_row, first_row+64))
    return pixels, tim[20+clut*32:20+(clut+1)*32]


def basement_pickups(disc):
    ampoule = model_corners(disc.read("ITEM/UNQ22.TMD"), (65, 66, 126), (139, 15), 128, 128)
    shells = model_corners(disc.read("ITEM/UNQC2.TMD"), (48, 51, 92), (907, 15), 128, 64, u_offset=192)
    return (ampoule + prompt_data(disc, 7, map_bearings=True, otherworld=True) +
            shells + prompt_data(disc, 9, map_bearings=True, otherworld=True))


def restroom_shotgun(disc):
    model = model_corners(disc.read("ITEM/UNQA2.TMD"), (80, 84, 160), (651, 15), 128, 128, u_offset=128)
    return model + prompt_data(disc, 40, map_bearings=True, otherworld=True), *tim00_tile(disc, 128, 128, 10)
