"""Prepare the original game-over lettering and tips for the top screen."""
import struct

from notebook import font16


def unpack(packed):
    return bytes((pixel >> shift) & 15 for pixel in packed for shift in (0, 4))


def pack_page(palette, pixels):
    # Each USA tip is a 320x240 TIM with at most 255 columns of ink.
    # Keep a native-size window without clipping text at either edge.
    columns = [x for x in range(320) if any(pixels[x::320])]
    if not columns or columns[-1]-columns[0] >= 256 or any(pixels[:24*320]) or any(pixels[216*320:]):
        raise ValueError("game-over lettering outside the LCD window")
    left = max(columns[-1]-255, min(32, columns[0]))
    data = bytearray(palette)
    for y in range(24, 216):
        start = y*320+left
        line = pixels[start:start+256]
        data.extend(a | (b << 4) for a, b in zip(line[::2], line[1::2]))
    return data


def game_over_data(disc):
    widths, glyphs, palette = font16(disc)
    title = bytearray(320*240)
    x = 104
    for char in "GAME OVER":
        if char == " ":
            x += 6
            continue
        glyph = ord(char)-39
        pixels = unpack(glyphs[glyph*96:(glyph+1)*96])
        for y in range(16):
            start = (104+y)*320+x
            title[start:start+12] = pixels[y*12:(y+1)*12]
        x += widths[glyph]
    data = bytearray(b"SHGO")
    data.extend(pack_page(palette, title))
    for tip in range(1,16):
        tim = disc.read(f"TIM/TIPS_E{tip:02d}.TIM")
        if ((struct.unpack_from("<III4H", tim) != (16, 8, 44, 0, 0, 16, 1)) or
                struct.unpack_from("<I4H", tim, 52) != (38412, 0, 0, 80, 240)):
            raise ValueError("unexpected game-over tip image")
        pixels = unpack(tim[64:64+38400])
        data.extend(pack_page(tim[20:52], pixels))
    return data
