"""Prepare the local SD data used by the DSi port."""
import argparse
import os
import struct
import tempfile
from pathlib import Path

from asset_manifest import NAME as MANIFEST_NAME, manifest_bytes
from church_bell import church_bell_data
from disc import body_program, open_disc
from environment import room_environments
from music import field_music
from game_over import game_over_data
from harry import card_slot_frames, movement_data, player_data
from notebook import notebook_data
from paper_map import paper_map_data
from inventory import inventory_data
from movie import movie_data
from cafe import cafe_assets, cafe_pickups, cafe_window
from opening import opening_assets
from phone import phone_data
from pickup import alley_pickups, church_pickups, eclipse_keys, levin_pickups, prompt_data, town_reach
from vab import convert_tones, field_banks, radio_bank
from room import CELL_ASSETS, camera_roads, field_messages, map_interactions, map_transitions, school_door_notices, school_room
from old_town import balkan_church, bridge_control, dog_yard, gordon_house, gordon_yard, levin_house, levin_yard, school_street, sketchbook_alley
from dahlia import dahlia_data, dahlia_voices
from drawbridge import drawbridge_data
from weapon import firearm_data, melee_data
from enemy import cafe_enemy, alley_enemies, school_stalkers
from groaner import groaner
from creeper import school_creepers
from air_screamer import town_bird
from split_head import split_head_data
from xa import dialogue, map_dialogue, restroom_stall_audio

OUTPUT = Path(__file__).resolve().parents[1] / "dist/sh1dsi"


def indexed_tim(data, mode):
    magic, flags, pal_length, _, _, colors, rows = struct.unpack_from("<III4H", data)
    if (magic, flags) != (16, 8 | mode) or colors != (16, 256)[mode]:
        raise ValueError("unexpected indexed TIM format")
    if pal_length != 12 + 2 * colors * rows:
        raise ValueError("invalid TIM palette length")
    img = 8 + pal_length
    length, _, _, words, height = struct.unpack_from("<I4H", data, img)
    if length != 12 + words * 2 * height or img + length > len(data):
        raise ValueError("invalid TIM image length")
    return data[20:20 + 2 * colors], data[img + 12:img + length], words * 2, height


def effect_alpha(tim, palette):
    # Approximate subtractive blood and additive smoke with A3I5 coverage.
    clut = struct.unpack_from("<16H", tim, 20 + palette*32)
    levels = [max((c >> shift) & 31 for shift in (0, 5, 10)) for c in clut]
    peak = max(levels)
    if not peak:
        raise ValueError("empty effect palette")
    return [((7*v+peak//2)//peak) << 5 for v in levels]


def blood_pools(disc, body):
    # USA func_800622B8 indexes D_800AE5CC, D_800AE5F0 and D_800AE700
    # by animation status. The final s16 after the 17 offsets is padding.
    base = 0x80024B60
    starts = struct.unpack_from("<17h", body, 0x800AE5CC-base)
    spans = body[0x800AE5F0-base:0x800AE700-base]
    sizes = body[0x800AE700-base:0x800AE710-base]
    if (starts[0] or starts[-1] != 34 or len(spans) != 34*8 or len(sizes) != 16 or
            any(not 1 <= b-a <= 3 for a, b in zip(starts, starts[1:])) or min(sizes) < 4 or
            any(min(x, z) <= 0 for x, _, z, _ in struct.iter_unpack("<hhhh", spans))):
        raise ValueError("unexpected blood pool tables")
    # func_80062708 uses BLD at U=224, V=0..127. Use the same
    # subtractive-to-alpha conversion as the airborne blood sprites.
    tim = disc.read("TIM/BLD.TIM")
    _, pixels, stride, height = indexed_tim(tim, 0)
    if (stride, height) != (128, 256):
        raise ValueError("unexpected pool texture dimensions")
    alpha = effect_alpha(tim, 0)
    atlas = bytearray()
    for y in range(128):
        for texels in pixels[y*stride+112:(y+1)*stride]:
            atlas.extend((alpha[texels & 15], alpha[texels >> 4]))
    return b"SHBL" + bytes(starts) + sizes + spans + atlas


def particle_atlas(disc):
    # USA 1.1 env_effects.c. Three eight-frame blood sequences at U=64..159,
    # the flash at (224,128) and its smoke at (224,160..255).
    tim = disc.read("TIM/BLD.TIM")
    _, pixels, stride, height = indexed_tim(tim, 0)
    if (stride, height) != (128, 256) or struct.unpack_from("<H", tim, 18)[0] != 16:
        raise ValueError("unexpected particle TIM layout")
    result = bytearray(b"SHFX")
    for y in range(height):
        for u, v, width, palette in ((64, y, 96, 0), (224, y, 32, 3 if y < 160 else 4)):
            alpha = effect_alpha(tim, palette)
            start = v*stride + u//2
            for byte in pixels[start:start+width//2]:
                result.extend((alpha[byte & 15], alpha[byte >> 4]))
    # GameFs_BgEtcGfxLoad supplies the flare sprites. Fit the glow and
    # reflection into unused rows of the existing A3I5 atlas at U=96.
    tim = disc.read("TIM/BG_ETC.TIM")
    _, pixels, stride, height = indexed_tim(tim, 0)
    if (stride, height) != (64, 256) or struct.unpack_from("<H", tim, 18)[0] < 8:
        raise ValueError("unexpected BG_ETC flare layout")
    for tile, row in enumerate((6, 7)):
        clut = struct.unpack_from("<16H", tim, 20 + row*32)
        levels = [max((c >> shift) & 31 for shift in (0, 5, 10)) for c in clut]
        peak = max(levels)
        for y in range(32):
            for x in range(32):
                offset = 2*y*stride + 32*tile + x
                pair = (pixels[offset], pixels[offset+stride])
                total = sum(levels[b & 15] + levels[b >> 4] for b in pair)
                result[4 + (32*tile+y)*128 + 96+x] = ((7*total+2*peak)//(4*peak)) << 5
    # The streak is already a 32-pixel tile. Preserve dim diagonal strokes.
    clut = struct.unpack_from("<16H", tim, 20 + 5*32)
    for y in range(64, 96):
        for x in range(32):
            byte = pixels[y*stride+16+x//2]
            red = clut[byte >> (4*(x & 1)) & 15] & 31
            result[4+y*128+96+x] = min(7, (red+1)//2) << 5
    # GameFs_FlameGfxLoad. The last free 32-pixel tile is at (96,96).
    palette, pixels, stride, height = indexed_tim(disc.read("TIM/FLAME.TIM"), 0)
    if (stride, height) != (32, 64):
        raise ValueError("unexpected match flame layout")
    red = [colour & 31 for colour in struct.unpack("<16H", palette)]
    for y in range(32):
        for x in range(32):
            offset = 2*y*stride+x
            total = sum(red[b & 15]+red[b >> 4] for b in (pixels[offset], pixels[offset+stride]))
            result[4+(96+y)*128+96+x] = ((7*total+62)//124) << 5
    # uploadEffectTexture shares the first 32 transparent texels with the fog dither.
    if any(result[4:36]):
        raise ValueError("particle atlas overlaps the fog dither")
    return result


def town_notes(disc, body):
    # USA MAP2_S00 MapEvent_CherylsSketchbook and func_800E9470.
    overlay = disc.read("VIN/MAP2_S00.BIN")
    commands = struct.unpack_from("<2H", overlay, 0x800f1a10-0x800c9578)
    if commands != (0x104d, 0x1041):
        raise ValueError("unexpected sketchbook XA commands")
    # MAP2_S00 g_Gfx_LockTimFileIdxs, indexed by the three opened locks.
    files = list(disc.files)
    locks = struct.unpack_from("<8H", overlay, 0x800f1a14-0x800c9578)
    views = bytearray()
    for mask, index in enumerate(locks):
        code = "".join("X" if mask & (4 >> i) else c for i, c in enumerate("ABC"))
        if index >= len(files) or files[index] != f"TIM/DOOR_{code}.TIM":
            raise ValueError("unexpected door inspection index")
        views.extend(b"SHBG" + background(disc.read(files[index]), uv_height=239))
    pages = [prompt_data(disc, i, choices=False, map_bearings=True, subtitle=True, old_town=True)
             for i in range(18, 23)]
    def messages(*indices):
        return dialogue(disc, [prompt_data(disc, index, choices=False, map_bearings=True,
                                           subtitle=True, old_town=True) for index in indices], ())

    return {
        # USA MapEvent_HouseKeyUse and func_800EA6E0, first and later reads.
        "levinhouse.dat": levin_house(disc, body),
        "levinyard.dat": levin_yard(disc, body),
        "yarddrinks.dat": levin_pickups(disc, yard=True),
        "eclipse.dat": messages(35, 36, 37),
        "levinitems.dat": levin_pickups(disc),
        "levindoor.dat": messages(12, 31),
        "lockviews.dat": views,
        "locktext.dat": messages(32, 33, 34, 13, 58, 57, 56),
        "levinnotices.dat": field_messages(disc, "MAP2_S00", range(81, 86)),
        "keymap.dat": b"SHBG" + background(disc.read("TIM/KEYMAP.TIM"), uv_height=239),
        "keymaptext.dat": messages(52, 53, 54),
        "streetkeys.dat": eclipse_keys(disc),
        "dogyard.dat": dog_yard(disc, body),
        "yardkey.dat": eclipse_keys(disc, yard=True),
        "yardnotices.dat": field_messages(disc, "MAP2_S00", (91,)),
        # MapEvent_DoghouseNote and MapEvent_DoghouseKeyTake. Scripted
        # inspections can run before Harry ever visits the sketchbook alley.
        "townreach.dat": b"SHTG" + town_reach(disc),
        "townnotices.dat": field_messages(disc, "MAP2_S00", (56, 58, 106, 107, 117)),
        "schoolentry.dat": field_messages(disc, "MAP1_S00", (37, 38)),
        "dogclue.dat": messages(23),
        "stkennel.dat": b"SHBG" + background(disc.read("TIM/STKENNEL.TIM"), uv_height=239),
        "inkennel.dat": (b"SHBG" + background(disc.read("TIM/INKENNEL.TIM"), uv_height=239)
                         + prompt_data(disc, 27, map_bearings=True, old_town=True)),
        "schoolnote.dat": map_dialogue(disc, body, pages[:3], commands),
        "sketchbook.dat": dialogue(disc, pages[3:], ()),
        "toschool.dat": b"SHBG" + background(disc.read("TIM/TOSCHOOL.TIM"), uv_height=239),
        "sketchart.dat": b"SHBG" + background(disc.read("TIM/SKETCHBK.TIM"), uv_height=239),
    }


def background(data, uv_height=240):
    palette, pixels, stride, height = indexed_tim(data, 1)
    if (stride, height) != (320, 240):
        raise ValueError("expected a 320 by 240 event background")
    # Sample the center of each native LCD pixel across the whole PS1 frame.
    columns = [(2*x + 1)*5//8 for x in range(256)]
    rows = [((2*y + 1)*5//8*uv_height + uv_height//2)//240 for y in range(192)]
    image = bytes(pixels[v*stride+u] for v in rows for u in columns)
    return palette + image


def menu_image(image, extra_colors=()):
    # Retain the most used colors. Reserve index zero for the backdrop and
    # 192..255 for two font ramps, the menu gradient and screen-specific ink.
    from collections import Counter
    colors = struct.unpack_from("<256H", image)
    pixels = image[512:]
    frequent = Counter(pixels).most_common(191-len(extra_colors))
    palette = [0] + [colors[i] for i, _ in frequent] + list(extra_colors)
    translation = bytes(min(range(len(palette)), key=lambda i: sum(
        ((color >> bit & 31)-(palette[i] >> bit & 31))**2 for bit in (0, 5, 10)))
        for color in colors)
    palette.extend([0]*(192-len(palette)))
    return struct.pack("<192H", *palette) + pixels.translate(translation)


def menu_background(image):
    if len(image) != 512+256*192:
        raise ValueError("unexpected menu dimensions")
    return b"SHUI" + menu_image(image)


def boot_screens(disc):
    # Main and BootScreen_*ScreenDraw in the USA 1.1 executable. The
    # warning uses a 320x240 frame, both logos a 640x480 white field.
    data = bytearray(b"SHBT")
    data.extend(background(disc.read("1ST/2ZANKO_E.TIM")))
    for name, width, height in (("KONAMI", 384, 384), ("KONAMI2", 416, 160)):
        palette, pixels, stride, rows = indexed_tim(disc.read(f"1ST/{name}.TIM"), 0)
        if (stride*2, rows) != (width, height) or palette[-2:] != b"\xff\xff":
            raise ValueError(f"unexpected {name} boot image")
        # Each LCD pixel spans 2.5 source pixels in each direction.
        # Area sampling preserves the thin border on the first logo.
        colors = [tuple((c >> shift) & 31 for shift in (0, 5, 10))
                  for c in struct.unpack("<16H", palette)]
        indexes = {0x7fff: 0}
        image = bytearray(256*192)
        for y in range(192):
            v = y*5//2 - (480-height)//2
            if v+2 < 0 or v >= height:
                continue
            for x in range(256):
                u = x*5//2 - (640-width)//2
                if u+2 < 0 or u >= width:
                    continue
                total = [0, 0, 0]
                for sy, wy in enumerate((1, 2, 2) if y%2 else (2, 2, 1), v):
                    for sx, wx in enumerate((1, 2, 2) if x%2 else (2, 2, 1), u):
                        ink = 15
                        if 0 <= sx < width and 0 <= sy < height:
                            ink = (pixels[sy*stride+sx//2] >> (4*(sx%2))) & 15
                        for channel, level in enumerate(colors[ink]):
                            total[channel] += level*wx*wy
                rgb = sum(((value+12)//25) << (5*i) for i, value in enumerate(total))
                image[y*256+x] = indexes.setdefault(rgb, len(indexes))
        data.extend(struct.pack(f"<{len(indexes)}H", *indexes).ljust(512, b"\0"))
        data.extend(image)
    return data


def title_data(disc):
    # The US title is a single interlaced 320 by 480 TIM.
    palette, pixels, stride, height = indexed_tim(disc.read("TIM/TITLE_E.TIM"), 1)
    if (stride, height) != (320, 480):
        raise ValueError("unexpected title screen size")
    image = bytes(pixels[((2*y+1)*5//4)*stride+(2*x+1)*5//8]
                  for y in range(192) for x in range(256))
    return menu_background(palette + image)


def piano_cursor(data):
    # Gfx_CursorDraw samples a 32x32 region at UV (0,64) using CLUT row 0.
    palette, pixels, stride, height = indexed_tim(data, 0)
    if stride < 16 or height < 96:
        raise ValueError("cursor atlas is too small")
    colors = struct.unpack("<16H", palette)
    sprite = bytearray(16 * 16 * 2)
    for y in range(13):
        for x in range(13):
            u, v = (2*x + 1)*16//13, 64 + (2*y + 1)*16//13
            index = (pixels[v*stride + u//2] >> (4*(u % 2))) & 15
            color = colors[index]
            if color:
                struct.pack_into("<H", sprite, 2*(16*y + x), color | 0x8000)
    return sprite


def tower_data(disc):
    # Screen_BackgroundImgDrawBlackFadeIn maps V=239 to the edge at Y=240.
    images = b"".join(background(disc.read(f"TIM/{name}.TIM"), uv_height=239)
                      for name in ("CLOCK", "GOLD1", "SILVER1", "GOLD2", "SILVER2", "CLOCK12", "CLOCK5"))
    offsets = []
    messages = bytearray()
    for number in (15, 16, 19, 20, 17, 18):
        text = prompt_data(disc, number, first_floor=True, choices=False, map_bearings=True)
        if not 0 < struct.unpack_from("<H", text)[0] <= 40:
            raise ValueError("invalid clock tower message length")
        offsets.append(28+len(images)+len(messages))
        messages.extend(text)
    return struct.pack("<4s6I", b"SHT2", *offsets) + images + messages


def card_slot_data(disc):
    motion = card_slot_frames(disc) + prompt_data(disc, 30, choices=False,
                                                 map_bearings=True, otherworld=True)
    images = b"".join(background(disc.read(f"TIM/RECEPDR{i}.TIM"), uv_height=239) for i in (1, 2))
    text = b"".join(prompt_data(disc, n, choices=False, map_bearings=True, otherworld=True)
                    for n in (23, 25, 26, 27))
    return struct.pack("<4sI", b"SHR1", 8+len(motion)) + motion + images + text


def teacher_directory_data(disc):
    image = background(disc.read("TIM/RSCBOOK.TIM"), uv_height=239)
    # MAP1_S06's 7/16 modulation uses 128 as neutral on the PS1.
    palette = (sum(((color >> shift & 31)*7//8) << shift for shift in (0, 5, 10))
               for color, in struct.iter_unpack("<H", image[:512]))
    image = struct.pack("<256H", *palette) + image[512:]
    offsets = []
    pages = bytearray()
    for n in (24, 25, 26):
        offsets.append(16+len(image)+len(pages))
        pages.extend(prompt_data(disc, n, choices=False, map_bearings=True, boiler_return=True))
    return struct.pack("<4s3I", b"SHTD", *offsets) + image + pages


def roof_drain_data(disc):
    # MAP1_S03 events 7 and 15 use animation states 59 and 60.
    source = disc.read("ANIM/HB_M1S03.ANM")
    motion = source[(903-676)*156:(930-676)*156]
    if len(motion) != 27*156:
        raise ValueError("incomplete rooftop drain animation")
    images = b"".join(background(disc.read(f"TIM/{name}.TIM"), uv_height=239)
                      for name in ("HOLEKEY0", "BALLHOL1", "BALLHOLE", "HOLEKEY1"))
    offsets = []
    messages = bytearray()
    for number in (32, 35, 34, 36, 33):
        offsets.append(24+len(motion)+len(images)+len(messages))
        messages.extend(prompt_data(disc, number, choices=False, map_bearings=True, rooftop=True))
    return struct.pack("<4s5I", b"SHD2", *offsets) + motion + images + messages


def roof_valve_data(disc):
    overlay = disc.read("VIN/MAP1_S03.BIN")
    # Camera times and the two arrays of eye and watch coordinates.
    start = 0x800E1F7C - 0x800C9578
    times = overlay[start:start+12]
    poses = struct.unpack_from("<30i", overlay, start+12)
    camera = b"".join(struct.pack("<6i", *poses[i:i+3], *poses[i+15:i+18])
                      for i in range(0, 15, 3))
    source = disc.read("ANIM/HB_M1S03.ANM")
    motion = source[(1045-676)*156:(1093-676)*156]
    if len(motion) != 48*156:
        raise ValueError("incomplete valve animation")
    text = b"".join(prompt_data(disc, n, choices=n==40, map_bearings=True, rooftop=True)
                    for n in (31, 40, 41))
    return b"SHV2" + times + camera + motion + text


def locker_inspection_data(disc):
    # MAP1_S03 states 85 and 86 use clips 55 and 56.
    source = disc.read("ANIM/HB_M1S03.ANM")
    motion = source[(1008-676)*156:(1028-676)*156]
    if len(motion) != 20*156:
        raise ValueError("incomplete locker inspection animation")
    # Sfx 1434–1436 use MEP103 program 0, notes 55–57.
    samples = bytearray()
    tones = convert_tones(disc.read("SND/MEP103.VAB"),
                          [(0, 55, 98), (0, 56, 44), (0, 57, 64)], samples)
    art = background(disc.read("TIM/LOCKER1.TIM"), uv_height=239)
    text = prompt_data(disc, 43, choices=False, map_bearings=True, rooftop=True)
    return struct.pack("<4sI", b"SHLI", len(samples)) + motion + art + text + tones + samples


def courtyard_intro(disc):
    # MAP1_S02 commands 1053, 104F, 103D in USA XA bank 2.
    pages = [prompt_data(disc, n, choices=False, map_bearings=True, subtitle=True)
             for n in (15, 16, 17)]
    return dialogue(disc, pages, ((2140, 19, 15, 4), (1898, 33, 13, 2), (599, 67, 11, 7)))


def boiler_return_data(disc):
    # MAP1_S06 event 4. Message 15 contains only the first voice cue's delay.
    pages = [prompt_data(disc, n, choices=False, map_bearings=True, subtitle=True,
                         boiler_return=True) for n in (16, 17, 28, 29, 30)]
    return dialogue(disc, pages, ((1162, 48, 11, 2), (1555, 42, 12, 3)))


def prepare(cue, output_dir=OUTPUT, progress=None):
    output_dir = Path(output_dir)

    def report(step, label):
        if progress is not None:
            progress(step, 12, label)

    report(0, "Checking the USA 1.1 disc image")
    with open_disc(cue) as disc:
        report(1, "Reading cameras, music and maps")
        cameras = camera_roads(disc)
        particles = particle_atlas(disc)
        body = body_program(disc)
        pools = blood_pools(disc, body)
        environments = room_environments(disc, body)
        music = field_music(disc, body)
        inventory = inventory_data(disc, body, indexed_tim)
        transitions = map_transitions(disc)
        interactions = map_interactions(disc)
        player = player_data(disc)
        movement = movement_data(disc)
        maps = paper_map_data(disc, body, indexed_tim, menu_image)
        overlay = disc.read("VIN/MAP1_S01.BIN")
        # USA/maps/sym.map1_s01.txt and map1_s01.yaml identify the two tables.
        offset = 0x800DD500 - 0x800C9578
        tables = overlay[offset:offset+11] + overlay[offset+12:offset+17]
        data = (b"SHPL" + tables + piano_cursor(disc.read("TIM/BG_ETC.TIM"))
                + background(disc.read("TIM/PIANO1.TIM"))
                + background(disc.read("TIM/PIANO2.TIM")))
        # MAP1_S01 callbacks 8-10. Keep the keyboard and its close-up
        # resident, and stream message pages only during an inspection.
        def music_text(number):
            return prompt_data(disc, number, choices=number == 29, map_bearings=True)

        piano_text = b"SHP1" + b"".join(map(music_text, (47, 27, 28, 29)))
        score = (b"SHS1" + background(disc.read("TIM/SCORE.TIM"), uv_height=239)
                 + b"".join(map(music_text, (31, 23, 24, 25))))
        report(2, "Converting sound banks and boot screens")
        sounds = field_banks(disc.read("SND/MEP101.VAB"), disc.read("1ST/BASE.VAB"),
                             disc.read("SND/MEP100.VAB"), disc.read("SND/MEP102.VAB"),
                             disc.read("SND/MEP103.VAB"), disc.read("SND/MAP200.VAB"),
                             disc.read("SND/MAP000.VAB"), disc.read("SND/MAP001.VAB"),
                             disc.read("SND/MAP001_2.VAB"))
        radio = radio_bank(disc.read("1ST/BASE.VAB"))
        notices = school_door_notices(disc)
        notebook = notebook_data(disc, background)
        boot = boot_screens(disc)
        report(3, "Encoding the title movie")
        intro_film = movie_data(disc, "C1_20670")
        report(4, "Preparing Old Town and the opening movies")
        opening = opening_assets(disc, body, indexed_tim)
        opening["townbird.dat"] = town_bird(disc, body)
        opening["groaner.dat"] = groaner(disc, body)
        report(5, "Preparing the Cafe")
        opening.update(cafe_assets(disc, body))
        opening["bird.dat"] = cafe_enemy(disc)
        opening["cafewindow.dat"] = cafe_window(disc)
        opening["cafeitems.dat"] = cafe_pickups(disc)
        title = title_data(disc)
        options = menu_background(background(disc.read("TIM/OPTION.TIM")))
        game_over = game_over_data(disc)
        tower = tower_data(disc)
        hand = (b"SHV1" + background(disc.read("TIM/HAND.TIM"), uv_height=239)
                + prompt_data(disc, 15, choices=False, map_bearings=True))
        report(6, "Converting Midwich and the school streets")
        room = school_room(disc)
        corridor = school_room(disc, 32)
        east = school_room(disc, 31)
        first_floor = school_room(disc, 12)
        south = school_room(disc, 13)
        school_lobby = school_room(disc, 52)
        street = school_street(disc, body)
        night_street = school_street(disc, body, night=True)
        opening["sketchalley.dat"] = sketchbook_alley(disc, body)
        opening["alleyitems.dat"] = alley_pickups(disc)
        opening.update(town_notes(disc, body))
        yard = gordon_yard(disc)
        house = gordon_house(disc)
        church = balkan_church(disc)
        report(7, "Preparing the church and drawbridge")
        church_film = movie_data(disc, "M6_02112")
        church_scene = dahlia_data(disc)
        church_voices = dahlia_voices(disc)
        church_items = church_pickups(disc)
        bridge = bridge_control(disc)
        panel = drawbridge_data(disc)
        gordon_door = b"".join(prompt_data(disc, n, choices=False, map_bearings=True, old_town=True)
                               for n in (39, 41))
        directory = teacher_directory_data(disc)
        report(8, "Converting the courtyard and boiler room")
        north = school_room(disc, 16)
        upper_north = school_room(disc, 33)
        laboratory = school_room(disc, 34)
        equipment = school_room(disc, 35)
        courtyard = school_room(disc, 23)
        stalkers = school_stalkers(disc)
        creepers = school_creepers(disc, body)
        ambush = alley_enemies(disc)
        infirmary = school_room(disc, 9)
        basement = school_room(disc, 3)
        boiler = school_room(disc, 2)
        restored_boiler = school_room(disc, 2, boiler_return=True)
        boiler_return = boiler_return_data(disc)
        church_bell = church_bell_data(disc)
        clock_room = school_room(disc, 20)
        passage = school_room(disc, 22)
        far_tower = school_room(disc, 21)
        report(9, "Converting the Otherworld school")
        otherworld = school_room(disc, 24)
        intro = courtyard_intro(disc)
        otherworld_north = school_room(disc, 25)
        otherworld_lobby = school_room(disc, 26)
        otherworld_side = school_room(disc, 27)
        otherworld_east = school_room(disc, 28)
        otherworld_south = school_room(disc, 11)
        reception = school_room(disc, 8)
        slot = card_slot_data(disc)
        otherworld_west = school_room(disc, 10)
        storage = school_room(disc, 19)
        roof_stairs = school_room(disc, 18)
        rooftop = school_room(disc, 36)
        drain = roof_drain_data(disc)
        valve = roof_valve_data(disc)
        west_latch = b"".join(prompt_data(disc, n, choices=False, map_bearings=True, otherworld=True)
                              for n in (12, 13))
        restroom = school_room(disc, 14)
        otherworld_upper_west = school_room(disc, 17)
        otherworld_upper_east = school_room(disc, 37)
        otherworld_upper_north = school_room(disc, 4)
        otherworld_upper_south = school_room(disc, 5)
        otherworld_locker = school_room(disc, 38)
        locker_inspection = locker_inspection_data(disc)
        library_reserve = school_room(disc, 42)
        library = school_room(disc, 43)
        library_lock = b"".join(prompt_data(disc, n, choices=False, map_bearings=True, rooftop=True)
                                for n in (12, 37))
        east_classroom_south = school_room(disc, 44)
        east_classroom_north = school_room(disc, 45)
        east_door = b"".join(prompt_data(disc, n, choices=False, map_bearings=True, rooftop=True)
                             for n in (12, 13, 38))
        otherworld_basement = school_room(disc, 47)
        basement_storage = school_room(disc, 48)
        otherworld_boiler = school_room(disc, 49)
        split_head_arena = school_room(disc, 51)
        split_head = split_head_data(disc)
        report(10, "Preparing the final movie and equipment")
        alessa = movie_data(disc, "M4_02490")
        mens_restroom = school_room(disc, 50)
        stall_audio = restroom_stall_audio(disc)
        melee = melee_data(disc, body)
        firearms = firearm_data(disc, body)
        west_classroom_south = school_room(disc, 40)
        west_classroom_north = school_room(disc, 41)
        teachers_south = school_room(disc, 6)
        teachers_north = school_room(disc, 7)
        phone = phone_data(disc)
        classroom_north = school_room(disc, 29)
        classroom_south = school_room(disc, 30)
        cells = {f"{asset}.dat": school_room(disc, room_id) for room_id, asset in CELL_ASSETS.items()}
    assets = {
        **cells,
        **sounds,
        **music,
        **opening,
        "radio.dat": radio,
        "camera.dat": cameras,
        "environment.dat": environments,
        "particles.dat": particles,
        "blood.dat": pools,
        "transitions.dat": transitions,
        "interactions.dat": interactions,
        "player.dat": player,
        "movement.dat": movement,
        "papermap.dat": maps,
        "notebook.dat": notebook,
        "options.dat": options,
        "boot.dat": boot,
        "introfilm.dat": intro_film,
        "title.dat": title,
        "inventory.dat": inventory,
        "gameover.dat": game_over,
        "tower.dat": tower,
        "hand.dat": hand,
        "room.dat": room,
        "corridor.dat": corridor,
        "east.dat": east,
        "firstfloor.dat": first_floor,
        "south.dat": south,
        "schoollobby.dat": school_lobby,
        "schoolstreet.dat": street,
        "nightstreet.dat": night_street,
        "gordonyard.dat": yard,
        "gordonhouse.dat": house,
        "balkanchurch.dat": church,
        "churchfilm.dat": church_film,
        "dahlia.dat": church_scene,
        "dahliavoices.dat": church_voices,
        "churchitems.dat": church_items,
        "bridgecontrol.dat": bridge,
        "bridgepanel.dat": panel,
        "gordondoor.dat": gordon_door,
        "jammeddoors.dat": notices,
        "teacherdirectory.dat": directory,
        "north.dat": north,
        "uppernorth.dat": upper_north,
        "laboratory.dat": laboratory,
        "equipment.dat": equipment,
        "courtyard.dat": courtyard,
        **stalkers,
        **creepers,
        "alleyenemies.dat": ambush,
        "infirmary.dat": infirmary,
        "basement.dat": basement,
        "boiler.dat": boiler,
        "restoredboiler.dat": restored_boiler,
        "boilerreturn.dat": boiler_return,
        "churchbell.dat": church_bell,
        "clockroom.dat": clock_room,
        "passage.dat": passage,
        "fartower.dat": far_tower,
        "otherworld.dat": otherworld,
        "courtyardintro.dat": intro,
        "otherworldnorth.dat": otherworld_north,
        "otherworldlobby.dat": otherworld_lobby,
        "otherworldside.dat": otherworld_side,
        "otherworldeast.dat": otherworld_east,
        "otherworlduppereast.dat": otherworld_upper_east,
        "otherworlduppernorth.dat": otherworld_upper_north,
        "otherworlduppersouth.dat": otherworld_upper_south,
        "otherworldlocker.dat": otherworld_locker,
        "locker.dat": locker_inspection,
        "libraryreserve.dat": library_reserve,
        "library.dat": library,
        "librarylock.dat": library_lock,
        "eastclassroomsouth.dat": east_classroom_south,
        "eastclassroomnorth.dat": east_classroom_north,
        "eastdoor.dat": east_door,
        "otherworldbasement.dat": otherworld_basement,
        "basementstorage.dat": basement_storage,
        "otherworldboiler.dat": otherworld_boiler,
        "splitheadarena.dat": split_head_arena,
        "splithead.dat": split_head,
        "alessa.dat": alessa,
        "mensrestroom.dat": mens_restroom,
        "shotgunstall.dat": stall_audio,
        **firearms,
        **melee,
        "westclassroomnorth.dat": west_classroom_north,
        "westclassroomsouth.dat": west_classroom_south,
        "otherworldsouth.dat": otherworld_south,
        "reception.dat": reception,
        "cardslot.dat": slot,
        "otherworldwest.dat": otherworld_west,
        "westlatch.dat": west_latch,
        "storageroom.dat": storage,
        "roofstairs.dat": roof_stairs,
        "rooftop.dat": rooftop,
        "roofdrain.dat": drain,
        "roofvalve.dat": valve,
        "restroom.dat": restroom,
        "otherworldupperwest.dat": otherworld_upper_west,
        "teacherssouth.dat": teachers_south,
        "teachersnorth.dat": teachers_north,
        "phone.dat": phone,
        "classroomnorth.dat": classroom_north,
        "classroomsouth.dat": classroom_south,
        "piano.dat": data,
        "pianotext.dat": piano_text,
        "score.dat": score,
    }
    report(11, "Writing assets to the destination")
    manifest = manifest_bytes(assets)
    for name, content in assets.items():
        write_asset(output_dir / name, content)
    write_asset(output_dir / MANIFEST_NAME, manifest)
    report(12, "Wrote the asset manifest")


def write_asset(output, data):
    output.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as tmp:
        try:
            tmp.write(data)
            tmp.close()
            os.replace(tmp.name, output)
        finally:
            Path(tmp.name).unlink(missing_ok=True)
    print(f"Prepared {output.name} ({len(data)} bytes) in {output.parent}{os.sep}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cue", type=Path)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    try:
        prepare(args.cue, output_dir=args.output)
    except (KeyError, OSError, ValueError, struct.error) as error:
        parser.exit(1, f"Asset preparation failed: {error}\n")
