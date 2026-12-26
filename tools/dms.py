"""Read the camera and actor tracks of a USA 1.1 cutscene."""
# SPDX-License-Identifier: GPL-3.0-only
# DMS hold ranges follow silent-hill-decomp's Dms_KeyframeIdxGet.
# Copyright (C) 2026 shdecompilations
import struct


def transforms(disc, path, actors, cuts, *, local=False):
    data = disc.read(path)
    _, characters, segments, _, frames, offsets, x, y, z, entries = struct.unpack_from("<4BII3iI", data)
    if (characters, segments, frames, entries) != (len(actors), len(cuts), sum(n for _, n in cuts), 44):
        raise ValueError(f"unexpected {path} layout")
    if list(struct.iter_unpack("<2h", data[offsets:offsets+segments*4])) != cuts:
        raise ValueError(f"unexpected {path} camera cuts")
    # Outdoor origins can exceed signed Q8 range. Keep the offsets local
    # for those scenes and apply the origin after interpolation on ARM9.
    origin = x, y, z
    if local:
        x = y = z = 0
    indices = [28] + [entries+16*i for i in range(characters)]
    tracks = []
    for entry, expected in zip(indices, (b"%CAM", *actors), strict=True):
        n, holds, _, name, start, keyframes = struct.unpack_from("<HBB4sII", data, entry)
        if name != expected or not n:
            raise ValueError(f"unexpected {name} track in {path}")
        ranges = list(struct.iter_unpack("<3h", data[start:start+6*holds]))
        if len(ranges) != holds or any(not 0 <= first <= last < frames or not 0 <= hold < n
                                       for first, last, hold in ranges):
            raise ValueError(f"invalid holds in {path}")
        camera = name == b"%CAM"
        size = 16 if camera else 12
        track = []
        for i in range(frames):
            key = i
            for first, last, hold in ranges:
                if i < first:
                    break
                if i <= last:
                    key = hold
                    break
                key -= last-first
            offset = keyframes+size*min(n-1, key)
            values = struct.unpack_from("<8h" if camera else "<6h", data, offset)
            position = (values[0]+x, values[1]+y, values[2]+z)
            track.append((*position, values[3]+x, values[4]+y, values[5]+z, values[7]) if camera
                         else (*position, values[4]))
        tracks.append(track)
    return origin, zip(*tracks, strict=True)
