"""DSi room payload shared by flat files and individual SHS2 sectors."""
import struct
import sys
from pathlib import Path

MAGIC = b"SHR8"
HEADER = struct.Struct("<4sHHIIBBHiiBBH5I")
PAGE = struct.Struct("<IHHI")
# Offsets are relative to the payload, independent of sector placement.
SECTIONS = ("Textures", "Collision", "Resources", "Props", "Geometry")
LIMITS = dict(SceneBankC=80*1024, SceneBankD=128*1024, ChurchBankD=108*1024,
              ItemAtlasBytes=16*1024, ScenePaletteRows=96, PaletteRowBytes=32,
              TransitionLimit=80, DoorEndLimit=64, InteractionLimit=16, VisitLimit=32, InteractionKinds=26,
              RoomPropLimit=16, RoomPickupLimit=8, PickupPointLimit=4, PickupCornerLimit=352*3, PickupTileLimit=4, EventFlagLimit=52*32,
              RoomPageLimit=7, RoomBatchLimit=128, RoomVertexLimit=11000,
              # MAP2_S00 four-IPD junctions retain full collision and the central view.
              CollisionEdgeLimit=512, CollisionCylinderLimit=128, StreetExtentQ8=43*256,
              StreetVertexLimit=32768, StreetLightLimit=14*1024, SectorByteLimit=656*1024)
EDGE_HEIGHTS, FLOOR_PLANES, WIDE_VERTICES, GROUND_PLANES = 1, 2, 4, 8
HEIGHT_CYLINDERS, NORMALS = 16, 128

# ID zero is the static background. The remaining IDs name behavior, not
# individual objects. Visibility and pose are evaluated in room_prop.c.
PROPS = ("Static", "Pickup", "HangingSilver", "FallenSilver", "IntactHand", "OpenHand",
         "GoldAtHand", "BoilerUnwired", "BoilerReady", "BoilerGlow", "Fan", "PhoneDesk",
         "RoofBall", "RoofValve", "LockerLeaves", "LockerContents", "LockerBodyDoor",
         "LockerBodyContents", "BoilerLeaf", "ShotgunStall", "BoilerLift", "ArenaRotor",
         "DrawbridgeSpan", "Wheelchair", "CafeInside", "CafeIntact", "CafeBroken", "CafeOutside", "UntilEvent")
PROP_ARGS = {"UntilEvent": LIMITS["EventFlagLimit"], "Pickup": LIMITS["RoomPickupLimit"], "Fan": 2, "BoilerLeaf": 2, "ArenaRotor": 2}

# Optional atlas pages in bank C, after scenery. Width, bytes, CLUT rows.
KEY = (64, 2048, 1)
WATER = (128, 8192, 1)
ATLASES = {
    "Silver": (KEY,), "Medicine": ((64, 8192, 4),), "Chemical": (KEY,),
    "Statue": (KEY, (32, 4096, 2)), "Lobby": ((64, 4096, 2),),
    "Card": (KEY,), "Ball": (KEY,), "Phone": (KEY,), "Rain": (WATER,),
    "Drain": (KEY, (64, 4096, 1)), "Locker": (KEY,), "Gordon": (KEY,),
    "Ammunition": ((64, 8192, 3),), "Shotgun": (KEY,), "Arena": (WATER,),
}
# Existing overlay callbacks consume their own resource section.
RESOURCES = {2: "Boiler", 7: "Phone", 9: "Medicine", 12: "Latch", 19: "Ball",
             20: "Tower", 22: "Ladder", 24: "Drain", 26: "Lobby", 29: "Card",
             34: "Statue", 35: "Chemical", 36: "Rain", 38: "Locker", 39: "Silver",
             48: "Ammunition", 49: "Lift", 50: "Shotgun", 51: "Arena"}
KINDS = ("None", *sorted(set(RESOURCES.values()) | {"Gordon"}))
EMPTY = {"None", "Phone", "Rain"}


def bank_d_bytes(room):
    # Balkan Church reserves two item tiles and Dahlia.
    return LIMITS["ChurchBankD" if room == 56 else "SceneBankD"]


def encode(room, flags, split, origin, pages, batches, texture, palette, collision,
           resources, props, geometry, *, restored=False, sector=False):
    row_bytes = LIMITS["PaletteRowBytes"]
    kind = "Gordon" if restored else RESOURCES.get(room, "None")
    atlas = ATLASES.get(kind, ())
    scene = len(pages)-len(atlas)
    if not (0 < scene <= len(pages) <= LIMITS["RoomPageLimit"] and
            0 < batches <= LIMITS["RoomBatchLimit"] and 0 <= split < scene and
            len(palette) % row_bytes == 0 and len(palette) <= LIMITS["ScenePaletteRows"]*row_bytes and
            len(texture) % 8 == 0 and
            bool(resources) == (kind not in EMPTY)):
        raise ValueError(f"invalid room sections for {room} ({kind})")
    scene_bytes = pages[scene][0] if atlas else len(texture)
    bank_c = pages[split][0] if split else scene_bytes
    bank_d = bank_d_bytes(room)//1024
    if (bank_c > LIMITS["SceneBankC"] or scene_bytes-bank_c > bank_d*1024 or
            len(texture)-scene_bytes > LIMITS["ItemAtlasBytes"] or (split and atlas)):
        raise ValueError(f"room {room} exceeds texture banks")
    for i, (start, width, first, rows) in enumerate(pages):
        if not rows or first+rows > len(palette)//row_bytes or start % 8:
            raise ValueError(f"room {room} invalid page {i}")
        if i < scene:
            limit = bank_c if i < split else scene_bytes
            if (width not in (128, 256) or start+width*128 > limit or
                    (split and i >= split and start < bank_c)):
                raise ValueError(f"room {room} scenery page {i} crosses a bank")
    offset = scene_bytes
    for (width, size, rows), page in zip(atlas, pages[scene:]):
        if (page[0], page[1], page[3]) != (offset, width, rows):
            raise ValueError(f"invalid {kind} atlas")
        offset += size
    if offset != len(texture):
        raise ValueError(f"invalid {kind} texture size")
    payload = bytearray(HEADER.size)
    for page in pages:
        payload.extend(PAGE.pack(*page))
    payload.extend(texture)
    payload.extend(palette)
    ends = [len(payload)]
    for section in (collision, resources, props, geometry):
        payload.extend(section)
        ends.append(len(payload))
    if sector and len(payload) > LIMITS["SectorByteLimit"]:
        raise ValueError(f"room {room} sector exceeds prefetch buffer")
    HEADER.pack_into(payload, 0, MAGIC, len(pages), batches, len(texture), len(palette),
                     room, flags, split, *origin, KINDS.index(kind), scene, bank_d, *ends)
    return payload


def write_header(path):
    lines = [f'#define ROOM_MAGIC "{MAGIC.decode()}"', f'enum {{ RoomHeaderBytes = {HEADER.size}, RoomPageBytes = {PAGE.size} }};',
             'enum { ' + ', '.join(f'{key} = {value}' for key, value in LIMITS.items()) + ' };',
             'enum { ' + ', '.join('End'+name for name in SECTIONS) + ', RoomSectionCount };',
             'enum { ' + ', '.join('Resource'+name for name in KINDS) + ', ResourceCount };',
             f'enum {{ RoomEdgeHeights = {EDGE_HEIGHTS}, RoomFloorPlanes = {FLOOR_PLANES}, RoomWideVertices = {WIDE_VERTICES},',
             f'       RoomGroundPlanes = {GROUND_PLANES}, RoomHeightCylinders = {HEIGHT_CYLINDERS}, RoomNormals = {NORMALS} }};',
             'enum { ' + ', '.join('Prop'+name for name in PROPS) + ', PropKindCount };',
             '#ifdef ROOM_PROP_TABLES', 'static const uint16_t propArguments[PropKindCount] = {',
             '    ' + ', '.join(str(PROP_ARGS.get(name, 1)) for name in PROPS), '};', '#endif',
             '#ifdef ROOM_ASSET_TABLES', 'static const uint8_t requiredResource[] = {']
    lines.extend(f'    [{room}] = Resource{kind},' for room, kind in RESOURCES.items())
    lines.extend(['};', 'static const AtlasLayout atlasLayouts[ResourceCount] = {'])
    for name in KINDS:
        tiles = ATLASES.get(name, ())
        values = ', '.join('{%d, %d, %d}' % t for t in tiles)
        lines.append(f'    [Resource{name}] = {{.hasData = {int(name not in EMPTY)}, .count = {len(tiles)}' +
                     (', .pages = {' + values + '}' if tiles else '') + '},')
    path.write_text('\n'.join(lines + ['};', '#endif', '']), encoding='ascii')


if __name__ == "__main__":
    write_header(Path(sys.argv[1]))
