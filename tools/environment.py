"""Convert WorldEnv_MapPresetSet and the USA 1.1 lighting tables."""
import struct

from room import ROUTE_OVERLAYS


def room_environments(disc, body):
    base = 0x80024B60
    # Preset 8 is the muzzle flash. Maps 0:00, 1:06, 2:00 and 2:01 also select
    # explicit room and event overrides in their world object callbacks.
    used = {1, 3, 4, 6, 7, 8, 10, 13, 19}
    overlays = bytearray()
    for overlay, name in ROUTE_OVERLAYS:
        data = disc.read(f"VIN/{name}.BIN")
        info, = struct.unpack_from("<I", data, 4)
        if not 0 <= info - 0x8002500C < 16*16 or (info - 0x8002500C) % 16:
            raise ValueError(f"invalid MAP_INFOS address in {name}")
        flags = body[info - base + 6]
        interior = bool(flags & 4 and flags & 3)
        mode = data[4 + 0x16]
        pair = {0: 0, 1: int(interior), 2: 2 + int(interior), 3: 6}[mode]
        off, on = struct.unpack_from("<BB", body, 0x800A9F80 - base + 4*pair)
        weather = data[4 + 0x17]
        if weather not in (0, 1, 2):
            raise ValueError(f"unsupported weather in {name}")
        overlays.extend(struct.pack("<5B", overlay, flags, off, on, weather))
        used.update((off, on))

    curve = struct.unpack_from("<17i", body, 0x800AE1C0 - base)
    result = bytearray(struct.pack("<4sHH17B3x", b"SHWE", len(ROUTE_OVERLAYS), len(used), *curve))
    result.extend(overlays)
    for index in sorted(used):
        # s_WorldEnvPreset, 44 bytes. All current maps use fixed fog distances.
        pos = 0x800A93CC - base + 44*index
        flags, limit, light, spot, ambient, r, g, b, fog, distance = struct.unpack_from("<BBBx5hBxi", body, pos)
        if fog > 1 or body[pos+24]:
            raise ValueError(f"unsupported fog or overlapping tints in WorldEnv preset {index}")
        result.extend(struct.pack("<4B5hHI3s3s3s3x", index, flags, limit, light, spot, ambient,
                                  r, g, b, fog, distance, body[pos+20:pos+23],
                                  body[pos+33:pos+36], body[pos+37:pos+40]))
    return result
