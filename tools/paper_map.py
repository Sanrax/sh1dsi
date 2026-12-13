"""Pack USA 1.1 paper maps, floor links and event-indexed marking sprites."""
import struct

from church_bell import subtract

BASE = 0x80024B60
SHEETS = ("0TOWN", "SCLBF", "SCL1F", "SCL2F", "SCLRF")
LABELS = ("Town", "BF", "1F", "2F", "RF")


def page_marks(body, page):
    # func_80068E0C uses pairs of event bits. Both layers may be marked.
    sprites, points, start, end = struct.unpack_from("<IIHH", body, 0x800AEDBC-BASE+12*page)
    records = []
    for i in range((end-start)//2):
        x, y, first, second = struct.unpack_from("<bbBB", body, points-BASE+4*i)
        for layer, tile in enumerate((first, second)):
            if not tile:
                continue
            u, v, w, h = struct.unpack_from("<4B", body, sprites-BASE+4*tile)
            if not w or not h or u+w > 128 or v+h > 256:
                raise ValueError("invalid paper map marking")
            records.append(struct.pack("<Hbb4B", start+1+2*i+layer, x, y, u, v, w, h))
    return records


def ink_table(sheet, inks):
    # PS1 subtractive blending. Use a palette lookup on ARM9, including
    # when a second mark crosses a previous one (e.g. an opened lock).
    colors = struct.unpack_from("<192H", sheet)

    def closest(color):
        return min(range(192), key=lambda i: sum(
            ((color >> bit & 31)-(colors[i] >> bit & 31))**2 for bit in (0, 5, 10)))

    return bytes(closest(subtract(color, ink)) if ink else i
                 for i, color in enumerate(colors) for ink in inks)


def paper_map_data(disc, body, indexed_tim, menu_image):
    files = body[0x800A99B4-BASE:0x800A99B4-BASE+24]
    markings = body[0x800A99CC-BASE:0x800A99CC-BASE+24]
    links = body[0x800AE740-BASE:0x800AE740-BASE+48]
    anchors = body[0x800AE774-BASE:0x800AE774-BASE+112]
    pages = bytearray(struct.pack("<4sI", b"SHP3", len(SHEETS)) + bytes(24*12) + anchors)
    names = [s[7:-4] for s in sorted(disc.files) if s.startswith("TIM/MP_")]
    atlases = sorted(s for s in disc.files if s.startswith("TIM/MR_"))
    art = {}
    for page in (1, *range(5, 13)):
        name = names[files[page]]
        atlas = atlases[markings[page]]
        if art.setdefault(name, atlas) != atlas:
            raise ValueError("inconsistent paper map marking atlas")
    # Keep 32 shades for dark red lines on the gray or colored backgrounds.
    red = [r + (g << 5) + (g << 10) for r in range(1, 32, 2) for g in (0, r//2)]
    rows = [(2*y+1)*480//672 for y in range(336)]
    for name in SHEETS:
        palette, pixels, stride, height = indexed_tim(disc.read(f"TIM/MP_{name}.TIM"), 1)
        if (stride, height) != (320, 480):
            raise ValueError(f"unexpected paper map size for {name}")
        sheet = menu_image(palette + b"".join(pixels[y*stride:y*stride+stride] for y in rows), red)
        pages.extend(sheet)
        inks, _, _, _ = indexed_tim(disc.read(art[name]), 0)
        pages.extend(ink_table(sheet, struct.unpack("<16H", inks)))
    offsets = {}
    for atlas in sorted(set(art.values())):
        _, pixels, stride, height = indexed_tim(disc.read(atlas), 0)
        if (stride, height) != (64, 256):
            raise ValueError("unexpected paper map atlas size")
        offsets[atlas] = len(pages)
        pages.extend(pixels)
    for page in (1, *range(5, 13)):
        index = SHEETS.index(names[files[page]])
        struct.pack_into("<BBB5sI", pages, 8+12*page, index+1, *links[page*2:page*2+2],
                         LABELS[index].encode("ascii"), len(pages))
        records = page_marks(body, page)
        pages.extend(struct.pack("<II", offsets[atlases[markings[page]]], len(records)))
        pages.extend(b"".join(records))
    return pages
