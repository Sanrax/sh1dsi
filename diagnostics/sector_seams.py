"""Check that joined chunks omit only level, walkable parts of a seam."""

from old_town import CHUNK_SIZE, FLOOR_STEP, tile_seam_walls

width = CHUNK_SIZE // FLOOR_STEP
base = (0, 0, 0, 0, 0, 0)
too_high = (0, -512, 0, 0, 0, 0)
ground = bytes(width * width)
edge_x = (0, 0, 0, 4 * FLOOR_STEP, 0, -4096, 0, 0)
west = ((-CHUNK_SIZE, 0), [base], ground)
seams_x = {0: (west[0], 0, CHUNK_SIZE)}

assert list(tile_seam_walls([edge_x], seams_x, [west])) == [edge_x]

cells = bytearray(ground)
cells[width] = 255
cells[2 * width] = 1
east = ((0, 0), [base, too_high], cells)
assert list(tile_seam_walls([edge_x], seams_x, [west, east])) == [
    (0, FLOOR_STEP, 0, 3 * FLOOR_STEP, 0, -4096, 0, 0),
]

edge_z = (4 * FLOOR_STEP, 0, 0, 0, 4096, 0, 0, 0)
south = ((0, -CHUNK_SIZE), [base], ground)
seams_z = {0: (south[0], 1, CHUNK_SIZE)}
cells = bytearray(ground)
cells[0] = 1
cells[3] = 255
north = ((0, 0), [base, too_high], cells)
assert list(tile_seam_walls([edge_z], seams_z, [north, south])) == [
    (FLOOR_STEP, 0, 0, 0, 4096, 0, 0, 0),
    (4 * FLOOR_STEP, 0, 3 * FLOOR_STEP, 0, 4096, 0, 0, 0),
]

print("Both seam axes preserve voids, steps, and the authored edge direction.")
