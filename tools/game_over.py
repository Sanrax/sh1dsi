"""Prepare the original game-over lettering and tips for the top screen."""
import struct

from notebook import font_advance


def pack_page(palette, pixels, stride=320):
    columns = [(2*x+1)*5//8 for x in range(256)]
    rows = [(2*y+1)*5//8 for y in range(192)]
    data = bytearray(palette)
    for y in rows:
        line = pixels[y*stride:(y+1)*stride]
        data.extend(line[a] | (line[b] << 4) for a,b in zip(columns[::2],columns[1::2]))
    return data


def game_over_data(disc):
    font = disc.read("1ST/FONT16.TIM")
    image = 8 + struct.unpack_from("<I", font, 8)[0]
    if struct.unpack_from("<I4H", font, image) != (8204, 0, 0, 256, 16):
        raise ValueError("unexpected game-over font")
    title = bytearray(320*240)
    x = 104
    for char in "GAME OVER":
        if char == " ":
            x += 6
            continue
        glyph = ord(char)-39
        column = (glyph//21)*256 + (glyph%21)*12
        width = 0
        for y in range(16):
            start = image+12+512*y+column//2
            line = bytes((pixel >> shift) & 15 for pixel in font[start:start+6] for shift in (0,4))
            title[(104+y)*320+x:(104+y)*320+x+12] = line
            width = max(width, max((u+1 for u,pixel in enumerate(line) if pixel), default=0))
        x += font_advance(char,width)
    data = bytearray(b"SHGO")
    data.extend(pack_page(font[20:52],title))
    for tip in range(1,16):
        tim = disc.read(f"TIM/TIPS_E{tip:02d}.TIM")
        if ((struct.unpack_from("<III4H", tim) != (16, 8, 44, 0, 0, 16, 1)) or
                struct.unpack_from("<I4H", tim, 52) != (38412, 0, 0, 80, 240)):
            raise ValueError("unexpected game-over tip image")
        pixels = bytes((pixel >> shift) & 15 for pixel in tim[64:64+38400] for shift in (0,4))
        data.extend(pack_page(tim[20:52], pixels))
    return data
