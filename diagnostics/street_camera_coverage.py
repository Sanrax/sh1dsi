"""Verify the Old Town road selector covers the converted outdoor floor grids."""

from ctypes import CDLL, c_bool, c_int, c_void_p, create_string_buffer
from pathlib import Path
from struct import unpack_from
from sys import argv

asset_dir, camera_library = map(Path, argv[1:])
camera_data = (asset_dir / "camera.dat").read_bytes()
offset = 8
while offset < len(camera_data):
    map_id, road_count = unpack_from("<HH", camera_data, offset)
    offset += 4
    road_bytes = road_count * 24
    if map_id == 10:  # MAP2_S00
        roads = create_string_buffer(road_count.to_bytes(4, "little") +
                                     camera_data[offset:offset+road_bytes])
        break
    offset += road_bytes
else:
    raise AssertionError("MAP2_S00 camera roads are missing")

select = CDLL(str(camera_library.resolve())).cameraSelectRoad
select.argtypes = (c_void_p, c_int, c_int, c_int, c_int, c_bool)
street = (asset_dir / "schoolstreet.dat").read_bytes()
sector_count, = unpack_from("<I", street, 4)
covered = 0
for sector in range(sector_count):
    offset, = unpack_from("<I", street, 8 + 24*sector + 16)
    height_cylinders = street[offset:offset+4] == b"SHMF"
    pages, _, textures, palettes = unpack_from("<HHII", street, offset+4)
    origin_x, origin_z = unpack_from("<ii", street, offset+20)
    offset += 28 + 12*pages + textures + palettes
    edges, = unpack_from("<H", street, offset)
    offset += (4 if edges & 0x8000 else 2) + 16*(edges & 0x7fff)
    cylinders, = unpack_from("<H", street, offset)
    offset += 2 + (8 if height_cylinders else 6)*cylinders
    floors, = unpack_from("<H", street, offset)
    offset += 2
    for _ in range(floors):
        tile_x, tile_z, planes = unpack_from("<2hH", street, offset)
        offset += 6 + 10*planes
        for row in range(0, 160, 4):
            for column in range(0, 160, 4):
                if street[offset + 160*row + column] == 255:
                    continue
                x = 16*(origin_x + tile_x + 64*column + 32)
                z = 16*(origin_z + tile_z + 64*row + 32)
                assert select(roads, -1, x, z, 0, False) >= 0, (sector, x, z)
                covered += 1
        offset += 160*160

assert sector_count and covered
print(f"Found a camera road at {covered} sampled floor positions in {sector_count} sectors.")
