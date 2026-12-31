"""Build Midwich room streams from the original IPD instances and embedded LM."""
from collections import defaultdict
from pathlib import Path
import math
import struct

from harry import courtyard_look_frames, ladder_frames, pour_frames
from boiler import boiler_gate_data
from arena import fire_texture, lift_data, arena_data
from phone import receiver_texture
from locker import locker_body_data
from pickup import (basement_pickups, chemical_pickup, classroom_key, gold_pickup, gordon_key,
                    library_reserve_key, lobby_pickups, medical_pickups, picture_card, prompt_data, restroom_shotgun,
                    rubber_ball, silver_pickup, tim00_tile)
from vab import statue_sound


from room_format import (encode, LIMITS, PROPS, PROP_ARGS, EDGE_HEIGHTS as ROOM_EDGE_HEIGHTS, FLOOR_PLANES as ROOM_FLOOR_PLANES,
                         GROUND_PLANES as ROOM_GROUND_PLANES, WIDE_VERTICES as ROOM_WIDE_VERTICES,
                         NORMALS as ROOM_NORMALS)

# USA 1.1 e_MapIdx, matching source/map_overlay.h. Only read the overlays
# referenced by the packaged room catalog, excluding unbuilt and test maps.
MAP_NAMES = tuple(f"MAP{area}_S{scene:02d}"
                  for area, count in enumerate((3, 7, 5, 7, 7, 4, 6, 4))
                  for scene in range(count)) + ("MAPT_S00", "MAPX_S00")
ROUTE_OVERLAYS = tuple((index, MAP_NAMES[index]) for index in (0, 1, 3, 4, 5, 6, 8, 9, 10, 11))


SCHOOL_IPDS = {
    2: ("SC", 0, -1), 3: ("SC", 1, -1), 9: ("SC", 1, 3), 12: ("SC", 2, 1),
    13: ("SC", 3, 0), 16: ("SC", 3, 4), 20: ("SC", -3, -2), 21: ("SC", -4, -2),
    22: ("SC", -2, -2), 23: ("SC", -1, -2), 31: ("SC", -2, 1), 32: ("SC", -1, 0),
    33: ("SC", -1, 4), 34: ("SC", -2, 2), 35: ("SC", -3, 2), 39: ("SC", -3, 0),
    52: ("SC", 2, 0),
    4: ("SU", -1, 4), 5: ("SU", -1, 0), 6: ("SU", 0, 2), 7: ("SU", 0, 3),
    8: ("SU", 1, 0), 10: ("SU", 1, 1), 11: ("SU", 3, 0), 14: ("SU", 0, 0),
    17: ("SU", -3, 1), 18: ("SU", -2, -1), 19: ("SU", 2, 2), 24: ("SU", -1, -2),
    25: ("SU", 3, 4), 26: ("SU", 2, 3), 27: ("SU", 3, 3), 28: ("SU", 2, 1),
    29: ("SU", 3, 2), 30: ("SU", 3, 1), 36: ("SU", -1, -1), 37: ("SU", -2, 1),
    38: ("SU", -2, 0), 40: ("SU", -4, 2), 41: ("SU", -4, 3), 42: ("SU", -3, 3),
    43: ("SU", -2, 3), 44: ("SU", -1, 1), 45: ("SU", -1, 2), 47: ("SU", 1, -1),
    48: ("SU", 0, -2), 49: ("SU", 1, -2), 50: ("SU", 0, 1), 51: ("SU", 0, -1),
}
SCHOOL_OVERLAYS = {"MapSchoolGround": 3, "MapSchoolUpper": 4,
                   "MapOtherworldGround": 5, "MapOtherworldUpper": 6}


def school_cells():
    cells = Path(__file__).resolve().parents[1] / "source" / "school_cells.def"
    for line in cells.read_text().splitlines():
        if not line or line.startswith("//"):
            continue
        if not line.startswith("SCHOOL_CELL(") or not line.endswith(")"):
            raise ValueError(f"invalid school cell {line}")
        _, room, asset, overlay, x, z = line[12:-1].split(", ")
        yield int(room), asset, SCHOOL_OVERLAYS[overlay], int(x), int(z)


CELL_ASSETS = {}
for room_id, asset, overlay, cx, cz in school_cells():
    if room_id in SCHOOL_IPDS or asset in CELL_ASSETS.values():
        raise ValueError(f"duplicate school cell {asset}")
    SCHOOL_IPDS[room_id] = ("SC" if overlay < 5 else "SU", cx, cz)
    CELL_ASSETS[room_id] = asset


def camera_roads(disc):
    # USA map images start at 0x800C9578, four bytes before s_MapOverlayHdr.
    # See s_MapOverlayHdr.cameraPaths and VC_ROAD_DATA in the pinned decompilation.
    start, record_bytes, max_paths = 0x3D0, 24, 100
    result = bytearray(struct.pack("<4sHH", b"SHCR", 1, len(ROUTE_OVERLAYS)))
    for map_id, name in ROUTE_OVERLAYS:
        data = disc.read(f"VIN/{name}.BIN")
        roads = data[start:start+record_bytes*max_paths]
        for count in range(len(roads)//record_bytes):
            flag = roads[count*record_bytes+0x10]
            if flag & 1:  # VC_RD_END_DATA_F
                result.extend(struct.pack("<HH", map_id, count))
                result.extend(roads[:count*record_bytes])
                break
        else:
            raise ValueError(f"missing camera path terminator in {name}")
    return result


def map_point_tables(disc, name):
    # USA 1.1 s_MapOverlayHdr addresses are relative to the overlay's load base.
    load_base = 0x800C9578
    data = disc.read(f"VIN/{name}.BIN")
    points, functions, events = (p - load_base for p in struct.unpack_from("<III", data, 0x20))
    if not 0 <= points < functions <= events < len(data) or (functions - points) % 12:
        raise ValueError(f"invalid map point or event table in {name}")
    return data, points, (functions - points) // 12, events


def map_events(data, offset, name):
    for pos in range(offset, len(data) - 11, 12):
        required, complete, trigger, point, item, _, action = struct.unpack_from("<hhBBBBI", data, pos)
        if trigger & 15 == 15:  # EventTriggerType_EndOfArray
            return
        yield trigger, point, item, action, required, complete
    raise ValueError(f"missing event terminator in {name}")


def school_door_notices(disc):
    # A button event can still have a lock response when the route on
    # the other side isn't in the room catalog. Keep these edges separate.
    output = bytearray(b"SHJ3")
    for scene in (0, 1, 2, 3, 6):
        name = f"MAP1_S{scene:02d}"
        data, points, count, events = map_point_tables(disc, name)
        jammed, locked = [], []
        for trigger, point, _, action, required, done in map_events(data, events, name):
            # Button / TouchObbFacing / MapEvent_DoorJammed or DoorLocked.
            callback = action & 0x1fff
            if trigger != 0x23 or callback not in (10, 10 | (1 << 5)):
                continue
            if required or point >= count or done <= 867:
                raise ValueError(f"unexpected door notice in {name}")
            x, params, z = struct.unpack_from("<iIi", data, points+12*point)
            angle, width = (params >> 16) & 255, params >> 24
            if angle % 64 or not width:
                raise ValueError(f"unsupported door edge in {name}")
            group = jammed if callback == 10 else locked
            group.append(struct.pack("<iiBBH", x, z, angle//64, width, done))
        output.extend(struct.pack("<HH", len(jammed), len(locked)))
        output.extend(b"".join(jammed + locked))
    output.extend(prompt_data(disc, 11, choices=False, map_bearings=True))
    return output


def school_links(map_id, entries, points, data):
    # Reserve the scripted routes for room.c. These involve restored
    # variants, story keys, split stair cells or the directed restroom loop.
    scripted = {
        3: {3, 5, 13, 33, 34, 38, 50},
        4: set(),
        5: {10, 12, 26, 27, 28, 56, 80, 81},
        6: {9, 26, 32, 34, 37, 41, 42, 45, 46, 51, 52, 58},
    }
    if map_id not in scripted:
        return
    ipds = {cell: room for room, cell in SCHOOL_IPDS.items()}
    prefix = "SC" if map_id < 5 else "SU"
    doors = {}
    latches = {}
    for trigger, point, _, action, required, done in entries:
        if trigger != 0x23 or point in scripted[map_id]:
            continue
        if action & 31 == 6:
            doors[point] = (action >> 5) & 255, required
        if action & 0x1fff == (10 | (2 << 5)):
            latches[point] = done

    def endpoint(point):
        x, params, z = struct.unpack_from("<iIi", data, points+12*point)
        room = ipds[prefix, x//(40*4096), z//(40*4096)]
        width = params >> 24
        if not 0 < width < 64 or params & (63 << 16):
            raise ValueError("invalid school door extent or heading")
        return room, x, z, width

    for point, (other, required) in doors.items():
        if doors.get(other) != (point, required) or point == other:
            raise ValueError(f"unpaired door on map {map_id} point {point}")
        if point > other:
            continue
        if required and (latches.get(point), latches.get(other)) not in ((required, None), (None, required)):
            raise ValueError(f"unknown school door prerequisite {required}")
        for a, b in ((point, other), (other, point)):
            room, x, z, width = endpoint(a)
            _, dx, dz, _ = endpoint(b)
            latch = 0 if not required else 2 if a in latches else 1
            yield (x, z, dx, dz, map_id, map_id), room, width, latch


def overlay_tables(magic, version, first, second, first_limit, second_limit):
    # Directory entries use USA e_MapIdx. An empty packaged overlay still
    # has a valid offset. Zero denotes an overlay absent from this build.
    result = bytearray(struct.pack("<4sHH", magic, version, len(MAP_NAMES)))
    result.extend(bytes(8*len(MAP_NAMES)))
    for overlay, name in ROUTE_OVERLAYS:
        rows, links = first[overlay], second[overlay]
        if len(rows) > LIMITS[first_limit] or len(links) > LIMITS[second_limit]:
            raise ValueError(f"{name} exceeds {magic!r} capacity ({len(rows)}, {len(links)})")
        struct.pack_into("<IHH", result, 8+8*overlay, len(result), len(rows), len(links))
        result.extend(b"".join(rows))
        result.extend(b"".join(links))
    return result


def map_transitions(disc):
    record_bytes = 12
    routes = dict(ROUTE_OVERLAYS)
    transitions = {}
    links = []
    # MAP_EVENTS point IDs, not world coordinates. Each overlay carries
    # its own copy of the opposite arrival point for SysState_LoadOverlay.
    pairs = (
        ((1, 6, 83), (10, 1, 53)),    # Cafe 5to2 and Old Town
        ((10, 6, 53), (10, 7, 84)),  # Finney Street and the alley
        ((10, 8, 84), (10, 9, 85)),  # Inner gate to the sketchbook
        ((10, 22, 53), (10, 23, 86)),  # Levin Street house, flag 153
        ((10, 24, 86), (10, 25, 88)),  # Door of Eclipse
        ((10, 26, 88), (10, 27, 53)),  # back yard and west side of Levin
        # Both halves of the broken fence lead to a common arrival point
        # on each side. The fourth number is the destination point ID.
        ((10, 30, 53, 35), (10, 33, 87, 32)),
        ((10, 31, 53, 35), (10, 34, 87, 32)),
    )
    endpoints = {}
    for map_id, name in ROUTE_OVERLAYS:
        data, points, point_count, events = map_point_tables(disc, name)
        entries = list(map_events(data, events, name))
        if name == "MAP2_S00":
            # Entries 69 and 72 have identical travel and sound. The first
            # trip skips the ordinary fade and sets 158, triggering callback
            # 18 before control returns. Flag 157 persists after 159.
            if entries[69:73] != [(0x23, 24, 0, 0x80326, 159, 0),
                                  (0x23, 25, 0, 0x80306, 159, 0),
                                  (0, 0, 0, 0x24a, 158, 159),
                                  (0x23, 24, 0, 0x84326, 157, 158)]:
                raise ValueError("unexpected Door of Eclipse event sequence")
        # Callback 1 records the locked response. The open flag may also
        # be the prerequisite for travelling through an unlatched door.
        locked = {point: done for trigger, point, _, action, _, done in entries
                  if trigger == 0x23 and action & 0x1fff == (10 | (1 << 5)) and done > 867}
        for trigger, source, _, transition, required, complete in entries:
            state = transition & 31
            if state not in (5, 6):  # SysState_LoadOverlay or SysState_LoadRoom
                continue
            destination = (transition >> 5) & 255
            destination_map = (transition >> 25) & 63 if state == 5 else map_id
            if destination_map not in routes:
                continue
            if source >= point_count or destination >= point_count:
                raise ValueError(f"invalid transition point in {name}")
            sx, _, sz = struct.unpack_from("<iIi", data, points + source * record_bytes)
            dx, arrival, dz = struct.unpack_from("<iIi", data, points + destination * record_bytes)
            key = (sx, sz, dx, dz, map_id, destination_map)
            if trigger == 0x23:
                _, heading, width = struct.unpack_from("<i2x2B", data, points+source*record_bytes)
                endpoints[map_id, source, destination_map] = key, width, required, heading, destination
            rail = (transition >> 24) & 1  # s_EventData.setCameraRail
            # SysState_LoadArea_Update and Game_PlayerMapPositionSet apply
            # different placement rules using the destination's triggerParam1.
            placement = arrival >> 24
            flags = rail | (2 if placement >= 2 else 4 if placement == 1 else 0)
            sound_pair = (transition >> 19) & 31  # s_EventData.sfxPairIdx
            if sound_pair >= 25:
                raise ValueError(f"invalid area-load sound pair in {name}")
            opened = complete if complete > 867 else required if required > 867 else 0
            settings = (flags | (sound_pair << 3), (arrival >> 16) & 255, opened, locked.get(source, 0))
            if transitions.setdefault(key, settings) != settings:
                raise ValueError(f"conflicting arrival data in {name}")
        links.extend(school_links(map_id, entries, points, data))
    records, doors = defaultdict(list), defaultdict(list)
    indices = {}
    for key in sorted(transitions):
        out = records[key[4]]
        indices[key] = len(out)
        out.append(struct.pack("<4i4BHH", *key, *transitions[key]))
    for i, (key, room, width, latch) in enumerate(links):
        reverse = links[i ^ 1][0]
        heading = transitions[reverse][1]
        doors[key[4]].append(struct.pack("<HBBHBB", indices[key], room, width, 0, heading, latch))
    for pair in pairs:
        for (src, point, room, *arrival), (dest, other, target, *reverse) in (pair, pair[::-1]):
            key, width, gate, heading, destination = endpoints[src, point, dest]
            back, extent, required, inward, _ = endpoints[dest, other, src]
            if arrival:
                if src != dest or not reverse or arrival != [destination] or destination == other:
                    raise ValueError(f"inconsistent offset door {pair}")
            elif key[:4] != back[2:4]+back[:2] or transitions[key][1] != inward or (heading | inward) & 63:
                raise ValueError(f"inconsistent overlay door {pair}")
            if not width or not extent:
                raise ValueError(f"empty door trigger {pair}")
            doors[src].append(struct.pack("<HBBHBB", indices[key], room, width, gate, heading, 3 if arrival else 0))
            if src == dest:
                continue  # The next iteration emits the other end in the same block.
            doors[src].append(struct.pack("<HBBHBB", 0xffff, target, extent, required, inward, 0))
    return overlay_tables(b"SHTR", 8, records, doors, "TransitionLimit", "DoorEndLimit")


def field_messages(disc, name, indices):
    """Keep overlay order so conditional notices override their fallbacks."""
    data, points, count, offset = map_point_tables(disc, name)
    records, pages, locations = bytearray(), bytearray(), {}
    for i, (trigger, point, item, action, required, complete) in enumerate(map_events(data, offset, name)):
        if i not in indices:
            continue
        if trigger not in (0x22, 0x23) or item or action & 31 != 7 or point >= count:
            raise ValueError(f"unsupported inspection event {i} in {name}")
        x, params, z = struct.unpack_from("<iIi", data, points+12*point)
        angle, width = ((params >> 16) & 255, params >> 24) if trigger == 0x23 else (0, 0)
        if trigger == 0x23 and not width:
            raise ValueError(f"unsupported notice angle at {name} point {point}")
        message = (action >> 5) & 255
        if message not in locations:
            locations[message] = 8 + 20*len(indices) + len(pages)
            pages.extend(prompt_data(disc, message, choices=False, map_bearings=True, subtitle=True, map_name=name))
        records.extend(struct.pack("<iiIHHBBH", x, z, locations[message], required, complete, angle, width, i))
    if not 0 < len(indices) <= 32 or len(records) != len(indices)*20:
        raise ValueError(f"incomplete notice bank for {name}")
    return struct.pack("<4sI", b"SHN3", len(indices)) + records + pages


def map_interactions(disc):
    # Keep this order aligned with Interaction in field_event.c. The
    # callbacks there retain the live port's inventory and puzzle state.
    key_drain, ball_drain, roof_valve, north_valve, south_valve = range(5)
    boiler_switch, tower_inside, lobby_fan = range(5, 8)
    hand, card, stall, locker, directory, bridge, notebook, phone = range(8, 16)
    score, piano, cafe_exit, note, sketch, clue, kennel = range(16, 23)
    front_lock, key_map, rear_locks = 23, 24, 25
    east, west, south = 26, 27, 28
    # Entries list the activation + trigger, item, system state and
    # callback or message required at each USA 1.1 map point.
    button, item = 0x23, 0x33  # TouchObbFacing
    callback, message = 10, 7
    inspect_drain = (button, 0, callback, 7)
    use_ball = (item, 99, callback, 15)
    turn_gate = (button, 0, callback, 18)
    switch_events = tuple((button, 0, callback, action) for action in (18, 19, 23))
    save = 9
    scenes = (
        ("MAP1_S00", 2, ((30, boiler_switch, switch_events),)),
        ("MAP1_S00", 20, ((20, tower_inside, ((button, 0, message, 21),)),)),
        ("MAP1_S03", 36, (
            (17, key_drain, (inspect_drain,)),
            (18, key_drain, (inspect_drain,)),
            (19, ball_drain, (inspect_drain, use_ball)),
            (20, ball_drain, (inspect_drain, use_ball)),
            (21, roof_valve, ((button, 0, callback, 8), (button, 0, message, 31))),
        )),
        ("MAP1_S02", 49, ((39, north_valve, (turn_gate,)), (40, south_valve, (turn_gate,)))),
        ("MAP1_S02", 26, ((46, lobby_fan, ((button, 0, message, 48),)),)),
        ("MAP1_S01", 34, ((12, hand, ((button, 0, callback, 4), (item, 96, callback, 6))),)),
        ("MAP1_S02", 8, ((26, card, ((button, 0, callback, 10), (item, 85, callback, 11))),)),
        ("MAP1_S02", 50, ((37, stall, ((button, 0, callback, 15),)),)),
        ("MAP1_S03", 38, ((76, locker, ((button, 0, callback, 11), (button, 0, callback, 12))),)),
        ("MAP1_S00", 13, ((91, directory, ((button, 0, callback, 21),)),)),
        ("MAP2_S00", 53, (
            (12, clue, ((button, 0, callback, 11),)),
            (13, clue, ((button, 0, callback, 11),)),
            (14, clue, ((0x22, 0, callback, 11),)),
            (15, clue, ((0x22, 0, callback, 11),)),
            (16, kennel, ((button, 0, callback, 12),)),
            (22, front_lock, ((button, 0, callback, 16), (item, 65, callback, 16), (button, 0, callback, 1))),
        )),
        ("MAP2_S00", 86, (
            (107, notebook, ((button, 0, save, 5),)),
            (108, notebook, ((button, 0, save, 5),)),
            (24, rear_locks, ((button, 0, callback, 17), (item, 66, callback, 17),
                              (item, 67, callback, 17), (item, 68, callback, 17))),
            (29, key_map, ((button, 0, callback, 19),)),
            (135, east, ((0x11, 0, callback, 26),)),
            (136, west, ((0x11, 0, callback, 27),)),
        )),
        ("MAP2_S00", 85, (
            (10, note, ((0x22, 0, callback, 9),)),
            (11, sketch, ((0x22, 0, callback, 10),)),
        )),
        ("MAP2_S00", 57, ((54, bridge, ((item, 72, callback, 21), (button, 0, callback, 22))),)),
        ("MAP0_S01", 83, ((10, notebook, ((button, 0, 8, 1),)),
                          (6, cafe_exit, ((button, 0, callback, 5),)))),
        ("MAP1_S00", 9, ((89, notebook, ((button, 0, save, 4),)),)),
        ("MAP2_S00", 55, ((109, notebook, ((button, 0, save, 6),)),
                          (110, notebook, ((button, 0, save, 6),)),
                          (138, west, ((0x11, 0, callback, 27),)),
                          (137, south, ((0x11, 0, callback, 28),)))),
        ("MAP2_S00", 57, ((111, notebook, ((button, 0, save, 18),)),)),
        ("MAP2_S01", 56, ((10, notebook, ((button, 0, save, 7),)),)),
        ("MAP1_S02", 7, ((91, phone, ((0x13, 0, callback, 14),)),)),
        ("MAP1_S01", 39, (
            (15, score, ((button, 0, callback, 8),)),
            (16, piano, ((button, 0, callback, 9), (button, 0, callback, 10))),
        )),
    )
    records = defaultdict(list)
    actions = set()
    for name, room, points_to_export in scenes:
        data, points, point_count, offset = map_point_tables(disc, name)
        events = defaultdict(set)
        for trigger, point, required_item, action, required, complete in map_events(data, offset, name):
            # MAP2_S00 func_800EB824 changes one of flags 172–174.
            if name == "MAP2_S00" and point in (135, 136, 137, 138):
                if required or complete != 172 + (action >> 5) - 26:
                    raise ValueError("unexpected Old Town encounter flag")
            events[point].add((trigger, required_item, action & 31, (action >> 5) & 255))
        for point, interaction, expected in points_to_export:
            if point >= point_count or not events[point].issuperset(expected):
                raise ValueError(f"unexpected interaction at {name} point {point}")
            x, params, z = struct.unpack_from("<iIi", data, points + 12 * point)
            angle, width = (params >> 16) & 255, params >> 24
            # TouchPointFacing carries no width or rotation.
            if expected[0][0] == 0x22:
                if params:
                    raise ValueError(f"unexpected point parameters at {name} point {point}")
            elif expected[0][0] == 0x11:
                if not angle or not width or (params & 0xffff):
                    raise ValueError(f"invalid encounter box at {name} point {point}")
            elif not width:
                raise ValueError(f"unsupported facing edge at {name} point {point}")
            actions.add(interaction)
            records[MAP_NAMES.index(name)].append(struct.pack("<iiBBBB", x, z, room, interaction, angle, width))
    if actions != set(range(LIMITS["InteractionKinds"])):
        raise ValueError("missing field interaction")
    visits = defaultdict(list)
    for overlay, name in ROUTE_OVERLAYS:
        data, points, count, events = map_point_tables(disc, name)
        for trigger, point, _, action, required, done in map_events(data, events, name):
            # SysState_EventSetFlag with a TouchAabb or TouchObb trigger.
            if done <= 867 or action & 31 != 11 or trigger not in (0x11, 0x14):
                continue
            if point >= count:
                raise ValueError(f"invalid discovery point in {name}")
            x, params, z = struct.unpack_from("<iIi", data, points + 12*point)
            visits[overlay].append(struct.pack("<iiHH4B", x, z, required, done, overlay, trigger & 15,
                                      (params >> 16) & 255, params >> 24))
    return overlay_tables(b"SHIE", 6, records, visits, "InteractionLimit", "VisitLimit")



ROOM_LAYOUTS = {
    **dict.fromkeys(CELL_ASSETS, ROOM_EDGE_HEIGHTS),
    75: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES,
    76: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES,
    52: ROOM_WIDE_VERTICES,
    2: 0,
    3: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_GROUND_PLANES,
    4: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    5: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    38: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    40: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    41: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    42: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    43: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    44: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    45: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    47: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    48: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    49: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    50: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    51: ROOM_EDGE_HEIGHTS | ROOM_WIDE_VERTICES | ROOM_NORMALS,
    6: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    7: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    8: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    10: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    11: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_NORMALS,
    13: ROOM_EDGE_HEIGHTS,
    14: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    17: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    18: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    19: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    36: ROOM_EDGE_HEIGHTS | ROOM_WIDE_VERTICES | ROOM_NORMALS,
    37: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    20: 0,
    21: 0,
    22: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_GROUND_PLANES,
    23: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES,
    24: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_NORMALS,
    25: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    26: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    27: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    28: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES | ROOM_NORMALS,
    29: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    30: ROOM_EDGE_HEIGHTS | ROOM_NORMALS,
    31: ROOM_EDGE_HEIGHTS | ROOM_FLOOR_PLANES | ROOM_WIDE_VERTICES | ROOM_GROUND_PLANES,
    32: ROOM_EDGE_HEIGHTS,
}


def convex_parts(edges):
    # Follow the authored edges. Sorting around a centre can change a concave footprint.
    successors = dict(edges)
    if len(successors) != len(edges):
        raise ValueError("branched floor boundary")
    start = min(successors)
    corners = [start]
    while corners[-1] in successors:
        end = successors.pop(corners[-1])
        if end == start:
            break
        corners.append(end)
    if end != start or successors:
        raise ValueError("open or disconnected floor boundary")

    def cross(a, b, p):
        return (b[0]-a[0])*(p[1]-a[1]) - (b[1]-a[1])*(p[0]-a[0])

    if sum(cross((0, 0), a, b) for a, b in zip(corners, corners[1:]+corners[:1])) < 0:
        corners.reverse()
    # Emit an ear only when necessary. Convex footprints use one record.
    while len(corners) > 3:
        triples = list(zip(corners[-1:]+corners[:-1], corners, corners[1:]+corners[:1]))
        if all(cross(*triangle) > 0 for triangle in triples):
            break
        for index, (a, b, c) in enumerate(triples):
            if cross(a, b, c) > 0 and not any(
                    p not in (a, b, c) and cross(a, b, p) >= 0 and cross(b, c, p) >= 0 and cross(c, a, p) >= 0
                    for p in corners):
                yield (a, b, c)
                del corners[index]
                break
        else:
            raise ValueError("invalid ground floor footprint")
    if len(corners) < 3 or cross(*corners[:3]) <= 0:
        raise ValueError("degenerate ground floor footprint")
    yield corners


# MAP1_S02 and MAP2_S00 activate these IPD split groups while the
# corresponding passage is closed. Controller IDs match collision.c.
STALL_DOOR, BOILER_GATE, RAISED_SPAN = 1, 2, 3


def controlled_edges(ipd, origin, trigger):
    data = memoryview(ipd)[0x54:]
    x, z, nv, ns, ne, _, vp, _, ep = struct.unpack_from("<ii4B3I", data)
    result = bytearray()
    for i in range(ne):
        tx, tz, length, a, b, left, right = struct.unpack_from("<HHh4B", data, ep+10*i)
        if (tx >> 14)*4+(tz >> 14) != trigger:
            continue
        if max(a, b) >= nv or left >= ns or right != 255 or length <= 0:
            raise ValueError("invalid controlled collision split")
        ax, ay, az = struct.unpack_from("<3h", data, vp+6*a)
        bx, by, bz = struct.unpack_from("<3h", data, vp+6*b)
        ox, oz = x-origin[0], z-origin[1]
        result.extend(struct.pack("<8h", ax+ox, az+oz, bx+ox, bz+oz,
                                  ((tx & 0x3fff)^8192)-8192, ((tz & 0x3fff)^8192)-8192, ay, by))
    if len(result) != 4*16:
        raise ValueError("unexpected passage perimeter")
    return result


def edge_stream(edges, stride, controller=0, perimeter=b""):
    # Conditional edges form a prefix. An open passage skips the whole
    # prefix without checking event bits inside the per-edge loop.
    count = (len(perimeter)+len(edges))//stride
    # Match the collision buffer in source/collision.c, including the controlled prefix.
    limit = LIMITS["CollisionEdgeLimit"]
    if not 0 < count <= limit:
        raise ValueError(f"collision stream has {count} edges, expected 1 to {limit}")
    if not controller:
        return struct.pack("<H", count) + edges
    return struct.pack("<HBB", count | 0x8000, controller, len(perimeter)//stride) + perimeter + edges


def collision_edges(ipd, room):
    layout = ROOM_LAYOUTS.get(room)
    edge_heights = layout is not None and layout & ROOM_EDGE_HEIGHTS
    collision = memoryview(ipd)[0x54:]
    x, z, vertices, surfaces, count, cylinders, vert, surface, polygon = struct.unpack_from("<ii4B3I", collision)
    expected = {6: (0, 20480, 16, 3, 16, 0), 7: (0, 30720, 36, 5, 36, 0),
                2: (0, -10240, 35, 9, 43, 0), 3: (10240, -10240, 25, 4, 26, 0),
                4: (-10240, 40960, 25, 4, 26, 0), 5: (-10240, 0, 24, 5, 26, 0),
                38: (-20480, 0, 27, 5, 27, 0),
                40: (-40960, 20480, 44, 10, 44, 0), 41: (-40960, 30720, 48, 12, 50, 0),
                42: (-30720, 30720, 20, 5, 22, 0), 43: (-20480, 30720, 24, 6, 26, 0),
                44: (-10240, 10240, 40, 10, 42, 0), 45: (-10240, 20480, 40, 9, 40, 0),
                47: (10240, -10240, 30, 7, 33, 0),
                48: (0, -20480, 26, 5, 26, 0), 49: (10240, -20480, 38, 9, 44, 0),
                50: (0, 10240, 28, 4, 28, 0),
                51: (0, -10240, 12, 2, 12, 1), 52: (20480, 0, 40, 4, 40, 1),
                39: (-30720, 0, 51, 8, 51, 0), 32: (-10240, 0, 60, 10, 60, 0),
                31: (-20480, 10240, 69, 15, 71, 0), 12: (20480, 10240, 80, 21, 85, 0),
                13: (30720, 0, 80, 12, 80, 0), 11: (30720, 0, 33, 7, 35, 0), 9: (10240, 30720, 45, 11, 49, 0), 8: (10240, 0, 34, 6, 34, 0),
                10: (10240, 10240, 40, 9, 42, 0),
                14: (0, 0, 35, 6, 36, 0), 17: (-30720, 10240, 54, 14, 56, 0),
                18: (-20480, -10240, 19, 6, 24, 0),
                19: (20480, 20480, 38, 5, 38, 0),
                36: (-10240, -10240, 58, 8, 59, 0), 37: (-20480, 10240, 40, 9, 39, 0),
                20: (-30720, -20480, 16, 3, 16, 0), 21: (-40960, -20480, 16, 3, 16, 0),
                22: (-20480, -20480, 28, 8, 32, 0),
                23: (-10240, -20480, 204, 61, 236, 0), 24: (-10240, -20480, 172, 31, 175, 0),
                16: (30720, 40960, 33, 6, 34, 0), 25: (30720, 40960, 24, 4, 24, 0),
                26: (20480, 30720, 61, 7, 63, 0), 27: (30720, 30720, 16, 5, 20, 0),
                28: (20480, 10240, 51, 13, 53, 0),
                29: (30720, 20480, 34, 6, 34, 0), 30: (30720, 10240, 40, 6, 42, 0),
                33: (-10240, 40960, 40, 8, 40, 0), 34: (-20480, 20480, 38, 5, 38, 15),
                35: (-30720, 20480, 40, 7, 40, 0)}.get(room)
    if room in CELL_ASSETS:
        _, cx, cz = SCHOOL_IPDS[room]
        if ((x, z) != (cx*10240, cz*10240) or cylinders != int(room == 70) or
                not vertices or not surfaces or not count or vert+6*vertices > len(collision) or
                surface+12*surfaces > len(collision) or polygon+10*count > len(collision)):
            raise ValueError(f"invalid school collision table in {CELL_ASSETS[room]}")
    elif (x, z, vertices, surfaces, count, cylinders) != expected:
        raise ValueError("unexpected school collision header")
    output = bytearray()
    for i in range(count):
        tx, tz, length, a, b, floor, other = struct.unpack_from("<HHh4B", collision, polygon+10*i)
        if (max(a, b) >= vertices or floor >= surfaces or
                (other != 255 and other >= surfaces) or length <= 0):
            raise ValueError("invalid school collision split")
        if room in CELL_ASSETS:
            # Flat interiors use open ground at foot level. The exposed
            # boundaries of the higher surfaces are walls and furniture.
            height = struct.unpack_from("<h", collision, surface+12*floor+2)[0]
            if other != 255 or height >= -12:
                continue
            # West stairwells have an exterior shell outside the playable one.
            if room == 75 and not (5 <= i < 15 or floor >= 5):
                continue
            if room == 76 and not (20 <= i < 24 or i >= 30):
                continue
        # SCFF00 has an inner shell along the hallway, plus the benches
        # and counters. Its roof extends over the adjoining rooms.
        if room == 32 and not (floor in (1, 2, 3, 4, 5, 6) or
                               i in (36, 37, 49, 50, 51)):
            continue
        # SCFE01's inner shell supplies the walls behind the lockers and
        # the stair rail. Plane 13 is the floor and plane 14 starts outside.
        if room == 31 and (floor == 13 or (floor == 14 and i < 63) or other != 255):
            continue
        # The upper and basement stair flights share this first-floor chunk.
        # Retain the divider, back walls, and the end-wall door in the shell.
        if room == 12 and (other != 255 or floor in (10, 11) or
                           (floor < 3 and i not in (0, 1, 2, 5, 13, 17, 18))):
            continue
        # The boiler obstacles have shared internal splits. The basement
        # ramp meets the flat floor at edge zero, with a ceiling above both.
        if room == 2 and other != 255:
            continue
        # SC01FF's floor footprint does not follow the cellar alcoves.
        # Its inner shell starts at edge 16.
        if room == 3 and (i == 0 or 8 <= i < 16 or other != 255):
            continue
        # SU01FF has a descending flight and a corridor around its low end.
        if room == 47 and not (i < 4 or 11 <= i <= 15 or 22 <= i <= 24 or i >= 29):
            continue
        if room == 48 and not (4 <= i <= 7 or i >= 12):
            continue
        # Boiler corridors are formed by the exposed inner edges. The
        # shutter crossing is controlled by the two valve positions.
        if room == 49 and (i < 4 or i >= 36 or other != 255):
            continue
        # SU0001's stall perimeter is removed by event flag 96.
        if room == 50 and not (4 <= i < 16 or 20 <= i < 24):
            continue
        # The arena's other outlines are below the walkable grate.
        if room == 51 and floor != 1:
            continue
        # The outer roof perimeter lies beyond the playable shaft walls.
        if room in (20, 21) and i < 4:
            continue
        # Passable ground joins at shared edges. The inner shaft ledges
        # can block movement from the passage even though their tops cannot.
        if room == 22 and ((floor < 3 and i not in (4, 6, 10, 12)) or other != 255):
            continue
        # SC0300's inside walls and door jambs are part of the shell
        # above the ground. Keep its hall-facing outline.
        if room == 13 and (floor == 3 or (floor == 4 and i < 21)):
            continue
        # The alternate southern hallway's inside walls and the lockers.
        if room == 11 and not (i in (0, 4) or 7 <= i <= 14 or i >= 23):
            continue
        # SC0304's inner shell follows the usable hallway around its alcove.
        if room == 16 and (floor == 1 or (floor == 0 and not 5 <= i <= 12)):
            continue
        # SU0304 has an inner hallway shell and two locker banks. The
        # outer shells belong to the roof and the full ground plane.
        if room == 25 and (i < 4 or floor == 1):
            continue
        # Use the lobby's inner walls, the fan opening and the benches.
        if room == 26 and (other != 255 or i in (7, 8, 9, 12, 13, 14) or floor == 2):
            continue
        # The side hall's other splits outline the roof and its joins.
        if room == 27 and i not in (6, 8, 9, 10, 15, 18):
            continue
        # SU0201's center barrier and two stair flights share the hall.
        # The shared splits connect walkable planes.
        if room == 28 and (other != 255 or i < 5 or floor in (1, 3, 4)):
            continue
        # SUFE01 keeps the broken floor barrier across the upper hall.
        if room == 37 and (other != 255 or i < 5):
            continue
        # Use the authored inner walls and locker banks, omitting the outer
        # shells and internal splits.
        if room == 4 and not (5 <= i <= 12 or i >= 18):
            continue
        if room == 5 and (other != 255 or i < 4 or i > 20):
            continue
        if room == 38 and not 4 <= i <= 22:
            continue
        # Keep the inner shell, shelving and tables of both library rooms.
        if room in (42, 43, 44) and i not in (6, 8, 9, 10) and i < 14:
            continue
        # Use the inner shell and the furniture silhouettes on both floors.
        if room == 33 and 24 <= i < 32:
            continue
        if room == 34 and 22 <= i < 30:
            continue
        # The equipment room starts with eight edges outside the inner shell.
        if room == 35 and i < 8:
            continue
        # The infirmary walls meet at shared splits. Keep their exposed faces.
        if room == 9 and other != 255:
            continue
        # Keep the inner wall around both vestibules and the short fence.
        # The entrance and tower ramps remain traversable.
        if room == 23 and ((floor == 1 and i < 9) or floor in (37, 38, 39, 40) or
                           50 <= floor < 60 or other != 255):
            continue
        # The alternate courtyard includes two entrance ramps and the
        # diagonal tower ramp. Their surfaces belong to the floor query.
        if room == 24 and (other != 255 or floor in (7, 15, 16, 17, 18, 28, 29)):
            continue
        # Keep the inside shell and the desks. The outer shell is beyond
        # the usable classrooms. Shared edges 11 and 13 in room 30 lie outside it.
        if room in (29, 30, 40, 41, 45) and (i < 8 or (room in (30, 41) and i in (11, 13))):
            continue
        # SU0000 shares an outer shell with the stall partition.
        if room == 14 and (i < 4 or 8 <= i <= 11 or i == 19):
            continue
        # Keep SUFD01's corridor walls, two barriers and the lockers.
        if room == 17 and not (5 <= i <= 10 or i in (26, 27) or i >= 32):
            continue
        # SU0101's inside shell, cross-hall barrier and locker banks.
        if room == 10 and not (6 <= i <= 11 or i in (13, 14) or i >= 30):
            continue
        # The teachers' rooms share outer shells and overhead beams.
        # The northern room also has a desk and two low chairs.
        if room in (6, 7) and (i < 8 or 12 <= i < 16):
            continue
        # The roof flight's walkable planes share two ramp edges. Keep
        # the inside shell along the stair and door.
        if room == 18 and i not in (0, 10, 11, 17, 18, 22, 23):
            continue
        # The roof's railings, drain curb, and walls border the flat path.
        if room == 36 and not (i < 12 or 18 <= i <= 29 or i in (30, 34, 35, 36, 37, 38)):
            continue
        # Storage has separate outer shells, inside walls and pole/pile edges.
        if room == 19 and (i < 4 or 8 <= i < 12):
            continue
        if room == 8 and i < 8:
            continue
        # The normal lobby has an outer shell, an interior wall loop,
        # and both benches. The interior loop also closes the door leaves.
        if room == 52 and i < 8:
            continue
        if other != 255:
            raise ValueError("unexpected shared collision edge")
        ax, ay, az = struct.unpack_from("<3h", collision, vert+6*a)
        bx, by, bz = struct.unpack_from("<3h", collision, vert+6*b)
        # The top two bits of each tangent component are trigger flags.
        slope = struct.unpack_from("<2h", collision, surface+12*floor+8)
        expected_slope = {(3, 0): (-2735, 0), (31, 11): (2731, 0), (32, 5): (0, -31), (12, 7): (2778, 5), (12, 9): (-2753, 0),
                          (22, 4): (0, 2867), (22, 6): (0, 2841), (28, 5): (2785, 6), (28, 7): (-2740, 0),
                          (37, 4): (2882, 5)}.get((room, floor), (0, 0))
        if (tx | tz) & 0xc000 or slope != expected_slope:
            raise ValueError("unsupported school collision flags or slope")
        tx = ((tx ^ 8192) - 8192)
        tz = ((tz ^ 8192) - 8192)
        output.extend(struct.pack("<6h", (ax-5120), (az-5120),
                                  (bx-5120), (bz-5120), tx, tz))
        if edge_heights:
            output.extend(struct.pack("<2h", ay, by))
    stride = 16 if edge_heights else 12
    if room in (49, 50):
        trigger = BOILER_GATE if room == 49 else STALL_DOOR
        perimeter = controlled_edges(ipd, (x+5120, z+5120), trigger)
        output = edge_stream(output, stride, trigger, perimeter)
    else:
        output = edge_stream(output, stride)
    output = bytearray(output) + struct.pack("<H", cylinders)
    if room == 34:
        cylinder_offset, = struct.unpack_from("<I", collision, 0x18)
        for i in range(cylinders):
            flags, px, py, pz, radius = struct.unpack_from("<H4h", collision, cylinder_offset+10*i)
            if flags != 1 or py != -147 or not 0 < radius < 256:
                raise ValueError("unexpected lab obstacle cylinder")
            output.extend(struct.pack("<3h", px-5120, pz-5120, radius))
    if room == 51:
        cylinder_offset, = struct.unpack_from("<I", collision, 0x18)
        flags, px, py, pz, radius = struct.unpack_from("<H4h", collision, cylinder_offset)
        if (flags, py, radius) != (12, -128, 508):
            raise ValueError("unexpected arena cylinder")
        output += struct.pack("<3h", px-5120, pz-5120, radius)
    if room in (52, 70):
        cylinder_offset, = struct.unpack_from("<I", collision, 0x18)
        flags, px, py, pz, radius = struct.unpack_from("<H4h", collision, cylinder_offset)
        expected = (8, -110, 57) if room == 52 else (32, -128, 92)
        if (flags, py, radius) != expected:
            raise ValueError("unexpected school obstacle cylinder")
        output += struct.pack("<3h", px-5120, pz-5120, radius)
    if layout is None or not layout & ROOM_FLOOR_PLANES:
        return output

    floors = bytearray()
    floor_planes = {75: (1, 2, 3, 4), 76: (0, 1, 2, 3, 4), 17: range(1, 8), 18: (0, 1, 2), 10: (2, 3, 4, 5), 11: (3,), 3: (0, 1), 22: range(3, 8), 31: (11, 12), 23: (*range(37, 41), *range(50, 60)),
                    24: (15, 16, 17, 18, 28, 29), 25: (1,), 26: (2,), 28: range(1, 8), 37: (1, 2, 3, 4), 47: (1, 2)}[room]
    floor_count = 0
    for plane in floor_planes:
        edges = []
        for i in range(count):
            a, b, left, right = struct.unpack_from("4B", collision, polygon+10*i+6)
            if plane not in (left, right) or left == right:
                continue
            p, q = (struct.unpack_from("<3h", collision, vert+6*k)[::2] for k in (a, b))
            edges.append((p, q) if plane == left else (q, p))
        if (room == 28 and plane in (2, 4, 5)) or (room == 37 and plane in (2, 3, 4)):
            # Both east stair flights continue south. Close their polygon
            # footprints where the source omits the chunk seam.
            starts = {a for a, _ in edges}
            ends = {b for _, b in edges}
            start, = starts-ends
            end, = ends-starts
            if start[1] != -54 or end[1] != -54:
                raise ValueError("unexpected east hall floor seam")
            edges.append((end, start))
        if (room == 75 and plane == 3) or (room == 10 and plane == 4) or (room == 17 and plane in (2, 4, 5)):
            # Close the flat floor where the source joins the northern chunk.
            starts = {a for a, _ in edges}
            ends = {b for _, b in edges}
            start, = starts-ends
            end, = ends-starts
            if start[1] != 10268 or end[1] != 10268:
                raise ValueError("unexpected west hall floor seam")
            edges.append((end, start))
        if layout & ROOM_GROUND_PLANES:
            parts = convex_parts(edges)
        else:
            corners = set(point for edge in edges for point in edge)
            center_x = sum(x for x, _ in corners)
            center_z = sum(z for _, z in corners)
            n = len(corners)
            parts = (sorted(corners, key=lambda p: math.atan2(n*p[1]-center_z, n*p[0]-center_x)),)
        xref, y, zref, _, sx, sz = struct.unpack_from("<3hH2h", collision, surface+12*plane)
        equation = struct.pack("<5h", xref-5120, y, zref-5120, sx, sz)
        for part in parts:
            if not 3 <= len(part) <= 8:
                raise ValueError("unsupported floor boundary size")
            floors.append(len(part))
            for x, z in part:
                floors.extend(struct.pack("<2h", x-5120, z-5120))
            floors.extend(equation)
            floor_count += 1
    return output + struct.pack("<H", floor_count) + floors


# func_800571D0 maps s_ModelHeader.field_B_1 to this PS1 OT offset.
MODEL_OT_OFFSETS = (2, 0, 4, 33, 66, 99)


def batch_order(flags):
    # Group by projection and retain the separate translucent pass.
    return flags & 1, -MODEL_OT_OFFSETS[flags >> 3]


def model_directory(data):
    _, count, model_ptr = struct.unpack_from("<III", data, 4)
    models = {}
    for i in range(count):
        name, meshes, base, _, flags, ptr = struct.unpack_from("<8s4BI", data, model_ptr + 16*i)
        # Keep the distant wall layers as well as the near decal layer.
        # The switch default for 6 and 7 is the normal bucket.
        order = (flags >> 1) & 7
        layer = order << 3 if order < len(MODEL_OT_OFFSETS) else 0
        models[name.rstrip(b"\0")] = data, meshes, base, ptr, layer, flags
    return models


def infirmary_items(disc):
    # BG_ITEM.PLM uses four opaque CLUTs across two PS1 pages. The three
    # models sample only the first 64 columns. Pack those rows into one page.
    pixels = bytearray(64*256//2)
    colors = bytearray()
    for name, words, rows, dest, cluts in (
            ("ITEM/TIM00.TIM", 64, 128, 0, (0, 1)),
            ("TIM/BG_ETC.TIM", 32, 32, 128, (9, 10))):
        tim = disc.read(name)
        magic, flags, length, _, _, width, palettes = struct.unpack_from("<III4H", tim)
        image = 8 + length
        size, _, _, stride, height = struct.unpack_from("<I4H", tim, image)
        if (magic, flags, width, stride, height) != (16, 8, 16, words, 256) or max(cluts) >= palettes:
            raise ValueError("unexpected common item texture")
        if size != 12+2*stride*height or image+size > len(tim):
            raise ValueError("truncated common item texture")
        for y in range(rows):
            start = image+12+y*stride*2
            pixels[(dest+y)*32:(dest+y+1)*32] = tim[start:start+32]
        for row in cluts:
            palette = tim[20+row*32:52+row*32]
            if 0 in struct.unpack("<16H", palette):
                raise ValueError("unexpected transparent common item color")
            colors.extend(palette)

    overlay = disc.read("VIN/MAP1_S00.BIN")
    # g_CommonWorldObjectPoses[3..4] and Map_WorldObjectsInit's notebook.
    poses = [(b"PAD_NEAR", (int(61.8531*4096), int(-0.805*4096), int(140.6099*4096)),
              int(92.9*4096/360))]
    for i, name in ((3, b"DRINK_NE"), (4, b"AIDKIT_N")):
        x,y,z,rx,ry,rz = struct.unpack_from("<3i3h", overlay, 0x800dd71c-0x800c9578+20*i)
        if rx or rz:
            raise ValueError("unsupported common item rotation")
        poses.append((name, (x,y,z), ry))
    return pixels, colors, poses


def smoke_atlas(disc):
    # The PS1 smoke uses BLD.TIM's CLUT 4 and the three 32-pixel tiles
    # at U=224, V=160/192/224. Translate additive intensity to DS alpha.
    tim = disc.read("TIM/BLD.TIM")
    if struct.unpack_from("<III4H", tim) != (16, 8, 524, 0, 0, 16, 16):
        raise ValueError("unexpected smoke TIM palette")
    image = 532
    if struct.unpack_from("<I4H", tim, image) != (32780, 0, 0, 64, 256):
        raise ValueError("unexpected smoke TIM image")
    clut = struct.unpack_from("<16H", tim, 20+4*32)
    alpha = [((color & 31)*5+5)//11 << 5 for color in clut]
    pixels = bytearray()
    for y in range(160,256):
        offset = image+12+y*128+112
        for byte in tim[offset:offset+16]:
            pixels.extend((alpha[byte & 15], alpha[byte >> 4]))
    return pixels + bytes(32*32), struct.pack("<H", 0x7fff) + bytes(62)


def water_atlas(disc, *, gutter=False):
    water = disc.read("TIM/WATER.TIM")
    image = 8 + struct.unpack_from("<I", water, 8)[0]
    if struct.unpack_from("<II4H", water, 4) != (8, 76, 0, 0, 16, 2) or \
            struct.unpack_from("<I4H", water, image) != (8204, 0, 0, 32, 128):
        raise ValueError("unexpected water atlas")
    pixels = water[image+12:image+8204]
    if gutter:
        # The courtyard uses only the stream strips in the right half.
        pixels = b"".join(pixels[i+32:i+64] for i in range(0, len(pixels), 64))
    # The PS1 adds this low-intensity palette to the backdrop. Compensate
    # for the DSi's alpha blend against the gutter's average color.
    palette = bytearray(2)
    for color, in struct.iter_unpack("<H", water[22:52]):
        r, g, b = color & 31, color >> 5 & 31, color >> 10 & 31
        palette.extend(struct.pack("<H", (6+4*r) | ((5+4*g) << 5) | ((4+4*b) << 10)))
    return pixels, palette


# Assembly keys preserve the order of coincident and translucent faces.
# They are private to the converter. Pickup parameters are local bank slots.
SCHOOL_PROPS = {
    1: "HangingSilver", 2: "FallenSilver", 3: ("Pickup", 0), 4: ("Pickup", 1),
    5: ("Pickup", 0), 6: "IntactHand", 7: "OpenHand", 8: "GoldAtHand",
    9: "BoilerUnwired", 10: "BoilerReady", 11: "BoilerGlow",
    12: ("Pickup", 0), 13: ("Pickup", 1), 14: ("Fan", 0), 15: ("Fan", 1),
    16: ("Pickup", 0), 17: "PhoneDesk", 18: ("Pickup", 0), 19: "RoofBall",
    20: "RoofValve", 21: ("Pickup", 0), 22: "LockerLeaves", 23: "LockerContents",
    24: "LockerBodyDoor", 25: "LockerBodyContents", 26: ("Pickup", 0),
    27: ("BoilerLeaf", 0), 28: ("BoilerLeaf", 1), 29: ("Pickup", 0), 30: ("Pickup", 1),
    31: ("Pickup", 2), 32: "ShotgunStall", 33: ("Pickup", 0), 34: "BoilerLift",
    35: ("ArenaRotor", 0), 36: ("ArenaRotor", 1), 37: ("Pickup", 0),
}


def prop_table(pivots, behaviors, modes=None):
    """Return dense indices and pivots in the same V16 basis as the vertices."""
    if len(pivots) > LIMITS["RoomPropLimit"] or 0 in pivots:
        raise ValueError("room prop table exceeds local slots")
    local = {0: 0}
    table = bytearray(struct.pack("<H", len(pivots)))
    for state, pivot in sorted(pivots.items()):
        descriptor = behaviors[state]
        name, arg = (descriptor, 0) if isinstance(descriptor, str) else descriptor
        if name == "Static" or not 0 <= arg < PROP_ARGS.get(name, 1):
            raise ValueError(f"invalid room prop {descriptor}")
        local[state] = len(local)
        table.extend(struct.pack("<BBH3h", PROPS.index(name), modes[state] if modes else 0, arg, *pivot))
    return local, table


def rekey_tiles(page, page_info, cluts, groups, pages, palettes):
    # Different PS1 CLUTs on a single page can key different indices.
    # Remap only texels addressed by each CLUT. Check shared texels before
    # writing anything so overlapping tiles cannot silently change colour.
    offset, width, first, _ = page_info[page]
    pixels = pages[offset:offset+128*width]
    replacements = {}
    for row, clut in enumerate(cluts):
        key = clut.index(0) if 0 in clut else 0
        remap = [i ^ key if c else 0 for i, c in enumerate(clut)]
        for (_, mat, palette, flags), quads in groups.items():
            if mat != page or palette != row or flags & 4:
                continue
            for start in range(0, len(quads), 32):
                us, vs = quads[start+6:start+32:8], quads[start+7:start+32:8]
                for y in range(min(vs), max(vs)+1):
                    for x in range(min(us), max(us)+1):
                        i = y*width + x % width
                        value = remap[(pixels[i//2] >> (4*(i%2))) & 15]
                        if replacements.setdefault(i, value) != value:
                            raise ValueError(f"overlapping cutouts on page {page} row {row} at {x},{y}")
        struct.pack_into("<16H", palettes, (first+row)*32, *(clut[i ^ key] for i in range(16)))
    for i, value in replacements.items():
        shift = 4*(i%2)
        index = offset + i//2
        pages[index] = (pages[index] & ~(15 << shift)) | (value << shift)


def mesh_normals(model_data, matrix, state, normal_count, ref_count, normal_ptr):
    # The LM maps every corner to a normal and the vertex
    # used for the PS1 lighting query.
    corner_normals = []
    for i in range(normal_count):
        *normal, count = struct.unpack_from("<3bB", model_data, normal_ptr+4*i)
        rotated = [sum(matrix[3*a+k]*normal[k] for k in range(3)) >> 12 for a in range(3)]
        encoded = struct.pack("<3bB", *(max(-128, min(127, n)) for n in rotated), state)
        corner_normals.extend([encoded] * count)
    if len(corner_normals) != ref_count:
        raise ValueError("unexpected LM normal map")
    return corner_normals


def corner_normal(data, refs, normals, face, corner):
    index = face[16+corner]
    if index >= len(normals) or data[refs+index] != face[12+corner]:
        raise ValueError("LM normal refers to a different lighting vertex")
    return normals[index]


def lit_geometry(groups, normals, local, *, point_limit=LIMITS["RoomVertexLimit"]):
    result = bytearray()
    batches = sorted(groups.items(), key=lambda group: (batch_order(group[0][3]), group[0]))
    # Share points across texture seams within one object's local frame.
    # Keep each object's lighting contiguous even when translucent faces
    # are submitted in a later pass.
    points = {}
    corners = {}
    for key, quads in sorted(groups.items()):
        batch = bytearray()
        for vertex, normal in zip(struct.iter_unpack("<6s2s", quads),
                                  struct.iter_unpack("<4s", normals[key]), strict=True):
            position, uv = vertex
            if normal[0][3] != key[0]:
                raise ValueError("lighting vertex belongs to a different prop")
            point = points.setdefault(position + normal[0][:3] + bytes([local[key[0]]]), len(points))
            batch.extend(struct.pack("<H2s", point, uv))
        corners[key] = batch
    if len(points) > point_limit:
        raise ValueError("room lighting vertices exceed capacity")
    result.extend(struct.pack("<H", len(points)))
    result.extend(b"".join(points))
    for key, quads in batches:
        result.extend(struct.pack("<4BI", local[key[0]], *key[1:], len(quads)//32))
        result.extend(corners[key])
    return result


def school_room(disc, room=39, *, boiler_return=False):
    prefix, cx, cz = SCHOOL_IPDS[room]
    cx, cz = cx & 255, cz & 255
    data = disc.read(f"BG/{prefix}{cx:02X}{cz:02X}.IPD")
    if data[:4] != bytes((20, 0, cx, cz)):
        raise ValueError("unexpected school chunk coordinates")
    lm, = struct.unpack_from("<I", data, 4)
    mat_count = data[lm + 3]
    mat_ptr, = struct.unpack_from("<I", data, lm + 4)
    models = model_directory(memoryview(data)[lm:])

    pages = bytearray()
    palettes = bytearray()
    page_info = []
    color_keys = []
    scene_textures = []
    remapped_regions = {}
    for i in range(mat_count):
        material = lm + mat_ptr + i*24
        name = data[material:material+8].rstrip(b"\0").decode("ascii")
        tim = disc.read(f"BG/{name}.TIM")
        magic, flags, length, _, _, colors, rows = struct.unpack_from("<III4H", tim)
        image = 8 + length
        size, _, _, words, height = struct.unpack_from("<I4H", tim, image)
        if (magic, flags, colors, height) != (16, 8, 16, 256) or words not in (32, 64):
            raise ValueError(f"unexpected texture layout for {name}")
        page_info.append((len(pages), words*4, len(palettes)//32, rows))
        cluts = list(struct.iter_unpack("<16H", tim[20:20 + rows*32]))
        pixels = bytearray(tim[image+12:image+size])
        regions = ()
        unused_cutouts = ()
        if room == 5 and name == "SU2FTC1":
            regions = ((5, 0, 1, (64, 191, 192, 255)), (6, 0, 1, (240, 255, 96, 191)))
            unused_cutouts = ((4, 1, {11, 12, 13, 14, 15}, (32, 63, 192, 223)),)
        if room == 5 and name == "SU2FTC2":
            regions = ((2, 9, 0, (144, 191, 0, 255)), (3, 15, 0, (192, 255, 0, 159)))
            unused_cutouts = ((2, 9, {15}, (144, 191, 0, 255)),)
        if room == 5 and name == "SU2FTCH":
            unused_cutouts = ((1, 11, {13, 14, 15}, (0, 95, 128, 223)),)
        if room == 38 and name == "SU2FL2":
            regions = ((3, 1, 0, (64, 95, 128, 159)),)
            unused_cutouts = ((3, 1, {11, 12, 13, 14, 15}, (64, 95, 128, 159)),)
        if room in (42, 43) and name == "SU2FB11":
            # The lower strip uses a separate cutout index from the doors.
            regions = ((1, 1, 15, (0, 191, 160, 255)),)
        if room == 47 and name == "SUBFT2":
            # The stair grate and wall trim use separate cutout indices.
            regions = ((4, 13, 15, ((48, 95, 96, 191), (96, 143, 0, 191))),
                       (6, 10, 15, (144, 207, 128, 255)))
        if room in (23, 24) and name == "SC1FSE2":
            # The tree and window palettes each have their own cutout index.
            regions = ((2, 14, 0, (0, 63, 0, 127)), (4, 15, 0, (64, 159, 0, 63)))
        if room == 24 and name == "SC1FSEH":
            # The key uses index 5 in a separate tile of the courtyard atlas.
            regions = ((7, 5, 0, (64, 127, 96, 127)),)
        if room == 22 and name == "SC1FURA2":
            # The end-wall tile can share the shaft palette's cutout index.
            regions = ((5, 2, 15, (128, 239, 208, 255)),)
        if room == 26 and name == "SU1FTE1":
            regions = ((6, 2, 0, (32, 159, 160, 255)),)
        if room == 8 and name == "SU1FL2":
            # Rekey the two disjoint cutout tiles. The first tile uses
            # indices 0 through 10, with 10 transparent.
            for y in range(112, 256):
                start = y*words*2
                if any((b & 15) > 10 or b >> 4 > 10 for b in pixels[start:start+48]):
                    raise ValueError("unexpected reception cutout indices")
            cluts[1] = cluts[1][:11] + (cluts[1][0],)*5
            regions = ((1, 10, 0, (0, 95, 112, 255)), (4, 15, 0, (112, 175, 0, 95)))
        if room == 14 and name == "SU1FWW1":
            # The stall tile uses 10 as its key and stops before index 11.
            for y in range(128, 176):
                start = y*words*2+40
                if any((b & 15) > 10 or b >> 4 > 10 for b in pixels[start:start+24]):
                    raise ValueError("unexpected restroom cutout indices")
            cluts[1] = cluts[1][:11] + (cluts[1][0],)*5
            regions = ((1, 10, 0, (80, 127, 128, 175)),)
        if room == 14 and name == "SU1FWW2":
            regions = ((6, 15, 0, (96, 191, 128, 255)),)
        if room == 50 and name == "SU1FWM1":
            unused_cutouts = ((3, 10, {11, 12, 13, 14, 15}, (176, 223, 96, 143)),)
            regions = ((3, 10, 15, (176, 223, 96, 143)),)
        if room in (6, 40, 44, 45) and name == "SU2FC11":
            # The chain's tile uses index 0 while the door and window use 1.
            regions = ((3, 0, 1, (160, 207, 0, 143)),)
        if room == 18 and name == "SU3FTH":
            regions = ((1, 14, 15, (64, 127, 0, 63)), (2, 14, 15, (0, 63, 0, 47)))
        # Some tiles use a short palette padded with zero words. Verify
        # the unused indices before normalizing the page's real cutout key.
        for row, key, unused, rect in unused_cutouts:
            if {j for j, color in enumerate(cluts[row]) if not color} != unused | {key}:
                raise ValueError("unexpected padded cutout palette")
            left, right, top, bottom = rect
            for y in range(top, bottom + 1):
                start = y*words*2 + left//2
                stop = y*words*2 + right//2 + 1
                if any((b & 15) in unused or b >> 4 in unused for b in pixels[start:stop]):
                    raise ValueError("padded palette index appears in a cutout tile")
            remapped_regions[i, row] = (rect,)
            cluts[row] = tuple(1 if j in unused else color for j, color in enumerate(cluts[row]))
        for row, key, target, rect in regions:
            if {j for j, value in enumerate(cluts[row]) if not value} != {key}:
                raise ValueError("unexpected cutout palette")
            rects = rect if isinstance(rect[0], tuple) else (rect,)
            remapped_regions[i, row] = rects
            mask = key ^ target
            for left, right, top, bottom in rects:
                for y in range(top, bottom+1):
                    for j in range(y*words*2+left//2, y*words*2+right//2+1):
                        pixels[j] ^= mask | mask << 4
            cluts[row] = tuple(cluts[row][j ^ mask] for j in range(16))
        if room in (6, 7, 29, 40, 41, 44, 45) and name == "SU2FC11":
            if {i for i, color in enumerate(cluts[2]) if color == 0} != {0, 15}:
                raise ValueError("unexpected classroom cutout palette")
            # Both transparent indices share the door tile. Move them to
            # index 1, already used by the page's other cutout palette.
            remapped_regions[i, 2] = ((208, 255, 0, 127),)
            indices = (1, 0, *range(2, 15), 1)
            for y in range(128):
                for x in range(y*128+104, y*128+128):
                    value = pixels[x]
                    pixels[x] = indices[value & 15] | indices[value >> 4] << 4
            color = cluts[2]
            cluts[2] = (color[1], 0, *color[2:15], color[1])
        compound_cutouts = {(19, "SUBFO2"): (7, (176, 223, 160, 255)),
                            (48, "SUBFO2"): (7, (176, 223, 160, 255)),
                            (47, "SUBFT1"): (1, (208, 255, 0, 95)),
                            (50, "SU1FWM1"): (4, (176, 223, 144, 191))}
        if (room, name) in compound_cutouts:
            row, rect = compound_cutouts[room, name]
            if {i for i, color in enumerate(cluts[row]) if color == 0} != {0, 13}:
                raise ValueError(f"unexpected compound cutout palette in {name}")
            remapped_regions[i, row] = (rect,)
            left, right, top, bottom = rect
            indices = (15, *range(1, 13), 15, 14, 0)
            for y in range(top, bottom+1):
                for j in range(y*words*2+left//2, y*words*2+right//2+1):
                    value = pixels[j]
                    pixels[j] = indices[value & 15] | indices[value >> 4] << 4
            color = cluts[row]
            cluts[row] = (color[15], *color[1:13], color[15], color[14], 0)
        if room == 36 and name == "SU3F11":
            # This railing tile has four transparent palette entries.
            keys = {10, 13, 14, 15}
            palette = cluts[0]
            if {j for j, color in enumerate(palette) if not color} != keys:
                raise ValueError("unexpected roof railing cutout palette")
            remapped_regions[i, 0] = ((0, 63, 0, 79),)
            indices = tuple(15 if j in keys else j for j in range(16))
            for y in range(80):
                for j in range(y*128, y*128+32):
                    value = pixels[j]
                    pixels[j] = indices[value & 15] | indices[value >> 4] << 4
            cluts[0] = tuple(palette[1] if j in keys and j != 15 else color
                             for j, color in enumerate(palette))
        if room == 23 and name == "SC1FSEH":
            # The last CLUT is unreferenced in this IPD.
            cluts = cluts[:7]
            page_info[-1] = (*page_info[-1][:3], len(cluts))
        color_keys.append([0 in clut for clut in cluts])
        scene_textures.append((name, len(pixels), cluts))
        pages.extend(pixels)
        for clut in cluts:
            palettes.extend(struct.pack("<16H", *clut))

    # Group opaque polygons by texture and CLUT without duplicating any texture.
    groups = defaultdict(bytearray)
    normals = defaultdict(bytearray)
    layout = ROOM_LAYOUTS.get(room)
    if boiler_return:
        layout = ROOM_NORMALS
    if layout is not None:
        layout |= ROOM_NORMALS
    wide = room in (12, 16) if layout is None else (layout & ROOM_WIDE_VERTICES) != 0
    vertex_scale = 4 if wide else 8
    pivots = {}
    modes = {}

    def local_vertex(x, y, z):
        return (x-5120)*vertex_scale, -y*vertex_scale, -(z-5120)*vertex_scale

    def add_model(name, matrix, position, state=0, *, item_page=None):
        model_data, meshes, base, ptr, layer, model_flags = models[name]
        # func_80057090 selects the fixed-color FT4 path with field_B_4.
        # Mode 2 uses additive blending and neutral texture modulation.
        mode = (model_flags >> 4) & 3
        if mode not in (0, 2) or (mode and not state) or modes.setdefault(state, mode) != mode:
            raise ValueError(f"unsupported model lighting mode for {name!r}")
        if state:
            pivot = local_vertex(*position)
            if pivots.setdefault(state, pivot) != pivot:
                raise ValueError("inconsistent pivot for shared room object")
        for j in range(meshes):
            faces, nverts, normal_count, ref_count, prim, xy, z, normal_ptr, refs = struct.unpack_from(
                "<4B5I", model_data, ptr + 24*j
            )
            corner_normals = mesh_normals(model_data, matrix, state, normal_count, ref_count, normal_ptr)
            vertices = []
            for v in range(nverts):
                coord = (*struct.unpack_from("<hh", model_data, xy+4*v),
                         *struct.unpack_from("<h", model_data, z+2*v))
                transformed = [position[a] + (sum(matrix[3*a+k]*coord[k] for k in range(3)) >> 12)
                               for a in range(3)]
                vertices.append(local_vertex(*transformed))
            for k in range(faces):
                face = model_data[prim+20*k:prim+20*(k+1)]
                mat = face[7] & 127
                row = int.from_bytes(face[2:4], "little") >> 6
                u_offset = v_offset = 0
                untextured = mat == 127
                if untextured:
                    # Model_MaterialFlagsApply uses the no-material sentinel.
                    mat = row = 0
                if item_page is not None and room == 26:
                    # Two 64x64 tiles from TIM00 share the lobby item atlas.
                    if mat or row not in (0, 12):
                        raise ValueError("unexpected lobby item material")
                    row = int(row == 12)
                    u_offset, v_offset = 192*row, 64*row
                    mat = item_page
                elif item_page is not None and room == 48:
                    if (mat, row) not in ((0, 2), (0, 13)):
                        raise ValueError("unexpected basement supply material")
                    row, u_offset, v_offset = (0, 0, -128) if row == 2 else (2, 192, 64)
                    mat = item_page
                elif item_page is not None:
                    # BG_ETC rows 9/10 occupy CLUTs 2/3 in the atlas.
                    if (mat, row) not in ((0, 0), (0, 1), (1, 9), (1, 10)):
                        raise ValueError("unexpected common item material")
                    if mat == 1:
                        row -= 7
                        v_offset = 128
                    mat = item_page
                if mat >= len(page_info) or row >= page_info[mat][3]:
                    raise ValueError(f"invalid material {mat} or CLUT {row} on {name!r}")
                if remapped_regions:
                    us, vs = zip(*(face[i:i+2] for i in (0, 4, 8, 10)))
                    for (page, clut), rects in remapped_regions.items():
                        if page != mat:
                            continue
                        if row == clut:
                            valid = any(left <= min(us) <= max(us) <= right and top <= min(vs) <= max(vs) <= bottom
                                        for left, right, top, bottom in rects)
                        else:
                            valid = all(max(us) < left or min(us) > right or max(vs) < top or min(vs) > bottom
                                        for left, right, top, bottom in rects)
                        if not valid:
                            raise ValueError("texture region overlaps a different palette")
                # The PS1 blends textured pixels only when the CLUT entry
                # also has STP set. A blend-enabled cutout can be opaque.
                # The ordinary lit mesh path emits opaque GT4s even when
                # bit 15 is set. Only the alternate path copies the bit.
                translucent = mode == 2 or (model_flags & 1 and face[7] >> 7)
                if translucent and not untextured and item_page is None:
                    translucent = any(color & 0x8000 for color in scene_textures[mat][2][row])
                flags = layer | translucent | (color_keys[mat][row] << 1) | (untextured << 2)
                key = state, mat, row, flags
                group = groups[key]
                for corner in (0, 1, 3, 2):  # PS1 quad strip to DS perimeter
                    idx = face[12+corner] - base
                    if not 0 <= idx < nverts:
                        raise ValueError("vertex outside LM mesh")
                    uv = (0, 4, 8, 10)[corner]
                    u, v = face[uv:uv+2]
                    if item_page is not None:
                        if room == 48:
                            start = 128 if row == 0 else 64
                            valid_v = start <= v < start+64
                        else:
                            height = 64 if room == 26 else 32 if v_offset else 128
                            valid_v = v < height
                        if not 0 <= u-u_offset < 64 or not valid_v:
                            raise ValueError("common item UV outside atlas")
                    point = vertices[idx]
                    group.extend(struct.pack("<3hBB", *point, u-u_offset, v+v_offset))
                    normals[key].extend(corner_normal(model_data, refs, corner_normals, face, corner))

    infos, buffers = struct.unpack_from("<II", data, 20)
    for i in range(data[9]):
        buf = buffers + 24*i
        instances, = struct.unpack_from("<I", data, buf+12)
        for j in range(data[buf]):
            model, *pose = struct.unpack_from("<I9h2x3i", data, instances+36*j)
            info = infos + 16*model
            if data[info]:
                raise ValueError("music room references an external PLM")
            add_model(bytes(data[info+4:info+12]).rstrip(b"\0"), pose[:9], pose[9:])

    if room == 38:
        # MAP1_S03 animates both leaves of the former cat locker in unison.
        identity = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096)
        for name, position, state in ((b"TOBIRA00", (-58.81, -1.4, 18.02), 22),
                                      (b"TOBIRA01", (-58.81, -1.4, 18.02), 22),
                                      (b"HAKO1_HI", (-58.81, -1.4, 18.02), 23),
                                      (b"TOBIRA2_", (-61.0, -1.05, 20.97), 24),
                                      (b"HAKO2_HI", (-61.0, -0.9, 20.97), 25)):
            x, y, z = (int(v*4096) >> 4 for v in position)
            add_model(name, identity, (x + 20480, y, z), state)

    if room == 49:
        # MAP1_S02 Map_WorldObjectsInit. Only the two hinged doors rotate.
        identity = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096)
        for name, position, state in ((b"RING1_HI", (60.5, -1.04, -61.0), 0),
                                      (b"RING2_HI", (60.5, -1.04, -59.0), 0),
                                      (b"DOOR1_HI", (58.4, 0, -59.6), 27),
                                      (b"DOOR2_HI", (58.4, 0, -60.4), 28),
                                      (b"BOX_HIDE", (54.47, 0, -60.0), 34)):
            x, y, z = (int(v*4096) >> 4 for v in position)
            add_model(name, identity, (x-10240, y, z+20480), state)

    if room == 60:
        # MAP1_S01 Map_WorldObjectsInit places both sides of the locker door.
        identity = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096)
        for name in (b"TOBIRA00", b"TOBIRA01"):
            add_model(name, identity, (20480+(int(-58.81*4096)>>4), int(-1.3*4096)>>4, int(18.0198*256)))

    if room == 51:
        identity = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096)
        for name, y, state in ((b"SPHERE_H", 1.58, 35), (b"WHEEL_HI", -0.06, 36)):
            add_model(name, identity, (int(19.7*256), int(y*256), int(-19.1*256)+10240), state)

    if room == 50:
        # MAP1_S02's trap door and its original floor pickup.
        for name, position, yaw, state in ((b"DOOR_HID", (18.37, -0.8, 59.51), 0, 32),
                                           (b"GUN_HIDE", (17.8643, -0.04, 59.5135), -215.3, 33)):
            angle = int(yaw*4096/360)*math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            x, y, z = (int(v*4096)>>4 for v in position)
            add_model(name, (c,0,s,0,4096,0,-s,0,c), (x,y,z-10240), state)

    if room == 48:
        page = len(page_info)
        page_info.append((len(pages), 64, len(palettes)//32, 3))
        keys = []
        for tile in ((0, 128, 2), (192, 128, 14), (192, 64, 13)):
            pixels, colors = tim00_tile(disc, *tile)
            pages.extend(pixels)
            palettes.extend(colors)
            keys.append(colors[:2] == bytes(2))
        pages.extend(bytes(64*64//2))
        color_keys.append(keys)
        models.update(model_directory(disc.read("BG/BG_ITEM.PLM")))
        overlay = disc.read("VIN/MAP1_S02.BIN")
        for i, name in enumerate((b"AMPULE_N", b"SHELL_NE", b"SHELL_NE")):
            x,y,z,rx,ry,rz = struct.unpack_from("<3i3h", overlay, 0x800e1eec-0x800c9578+20*i)
            if rx or rz:
                raise ValueError("unsupported basement supply rotation")
            angle = ry*math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            add_model(name, (c,0,s,0,4096,0,-s,0,c), (x>>4,y>>4,(z>>4)+20480), 29+i, item_page=page)

    if room == 7:
        # Map_WorldObjectsInit places both parts of the original phone.
        angle = int(-78.3*4096/360)*math.tau/4096
        c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
        x, y, z = (int(v*4096)>>4 for v in (18.974, -0.9, 143.515))
        for name in (b"PHONE3_H", b"PHONE2_H"):
            add_model(name, (c,0,s,0,4096,0,-s,0,c), (x,y,z-30720), 17)
        receiver, clut = receiver_texture(disc)
        page_info.append((len(pages), 64, len(palettes)//32, 1))
        pages.extend(receiver)
        palettes.extend(clut)

    if room == 26:
        tim = disc.read("ITEM/TIM00.TIM")
        image = 8+struct.unpack_from("<I", tim, 8)[0]
        if (struct.unpack_from("<III4H", tim) != (16,8,524,176,0,16,16) or
                struct.unpack_from("<I4H", tim, image) != (32780,960,0,64,256)):
            raise ValueError("unexpected lobby item texture")
        page = len(page_info)
        page_info.append((len(pages), 64, len(palettes)//32, 2))
        for tile, clut in ((0, 0), (192, 12)):
            for y in range(64):
                offset = image+12+128*y+tile//2
                pages.extend(tim[offset:offset+32])
            palette = tim[20+32*clut:52+32*clut]
            if 0 in struct.unpack("<16H", palette):
                raise ValueError("unexpected transparent lobby item color")
            palettes.extend(palette)
        color_keys.append([False]*2)
        chunk_x, chunk_z = struct.unpack_from("<ii", data, 0x54)
        identity = (4096,0,0,0,4096,0,0,0,4096)
        # Map_WorldObjectsInit places two fans on the same axis.
        for state, position_z in ((14, 142.9), (15, 145.25)):
            add_model(b"FAN_HIDE", identity, (5120,-410,(int(position_z*4096)>>4)-chunk_z), state)
        models.update(model_directory(disc.read("BG/BG_ITEM.PLM")))
        overlay = disc.read("VIN/MAP1_S02.BIN")
        # g_CommonWorldObjectPoses[3..4].
        for i, name in ((3, b"AIDKIT_N"), (4, b"BULLET_N")):
            x,y,z,rx,ry,rz = struct.unpack_from("<3i3h", overlay, 0x800e1eec-0x800c9578+20*i)
            if rx or rz:
                raise ValueError("unsupported lobby prop rotation")
            angle = ry*math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            add_model(name, (c,0,s,0,4096,0,-s,0,c), ((x>>4)-chunk_x,y>>4,(z>>4)-chunk_z),
                      9+i, item_page=page)
    if room == 9:
        page = len(page_info)
        pixels, colors, poses = infirmary_items(disc)
        page_info.append((len(pages), 64, len(palettes)//32, 4))
        pages.extend(pixels)
        palettes.extend(colors)
        color_keys.append([False]*4)
        plm = disc.read("BG/BG_ITEM.PLM")
        models.update(model_directory(plm))
        # Keep separate batches for the two props gated by pickup flags.
        for state, (name, (x,y,z), heading) in zip((0, 3, 4), poses, strict=True):
            angle = heading * math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            add_model(name, (c,0,s,0,4096,0,-s,0,c), ((x>>4)-10240, y>>4, (z>>4)-30720), state,
                      item_page=page)
    if room != 39:
        extra = b""
        if room == 49:
            extra = boiler_gate_data(disc) + lift_data(disc)
        if room == 51:
            pixels, colors = fire_texture(disc)
            page_info.append((len(pages), 128, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
            extra = arena_data(disc)
        if room == 48:
            extra = basement_pickups(disc)
        if room == 50:
            source = disc.read("ANIM/HB_M1S02.ANM")
            motion = b"".join(source[(first-676)*156:(last-675)*156]
                              for first, last in ((903, 917), (918, 929)))
            if len(motion) != 27*156:
                raise ValueError("incomplete shotgun pickup animation")
            item, pixels, colors = restroom_shotgun(disc)
            page_info.append((len(pages), 64, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
            extra = motion + item
        if boiler_return:
            # MAP1_S06 keeps the red switch housing and puts KEY_HIDE on the floor.
            chunk_x, chunk_z = struct.unpack_from("<ii", data, 0x54)
            identity = (4096,0,0,0,4096,0,0,0,4096)
            angle = int(-37.45*4096/360)*math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            for name, coords, rotation, batch in (
                    (b"REDX_HID", (20.4568, -0.8345, -17.97), identity, 0),
                    (b"KEY_HIDE", (20.9021, -0.002, -17.26), (c,0,s,0,4096,0,-s,0,c), 37)):
                x, y, z = (int(v*4096)>>4 for v in coords)
                add_model(name, rotation, (x-chunk_x,y,z-chunk_z), batch)
            motion = disc.read("ANIM/HB_M1S06.ANM")[2*156:29*156]
            if len(motion) != 27*156:
                raise ValueError("incomplete K. Gordon key animation")
            item, pixels, colors = gordon_key(disc)
            page_info.append((len(pages), 64, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
            extra = motion + item
        elif room == 2:
            # MAP1_S00 places the two switch models and the green indicator.
            chunk_x, chunk_z = struct.unpack_from("<ii", data, 0x54)
            identity = (4096,0,0,0,4096,0,0,0,4096)
            for state, (name, x, y, z) in enumerate((
                    (b"REDX_HID", 20.4568, -0.8345, -17.97),
                    (b"R_HIDE_I", 19.5799, 0, -18.3),
                    (b"G_HIDE_I", 19.5799, 0, -18.3)), 9):
                position = ((int(x*4096)>>4)-chunk_x, int(y*4096)>>4, (int(z*4096)>>4)-chunk_z)
                add_model(name, identity, position, state)
            extra = b"".join(prompt_data(disc, n, first_floor=True, choices=n==29, map_bearings=True)
                             for n in (29, 30, 31))
        elif room == 20:
            extra = prompt_data(disc, 21, first_floor=True, choices=False, map_bearings=True)
        elif room == 22:
            extra = ladder_frames(disc)
        elif room == 24:
            extra = courtyard_look_frames(disc)
            # MAP1_S02 puts KEY_HIDE at the drain after the roof event.
            chunk_x, chunk_z = struct.unpack_from("<ii", data, 0x54)
            angle = int(-19.3*4096/360)*math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            x, y, z = (int(v*4096)>>4 for v in (-16.51, -0.11, -51.54))
            add_model(b"KEY_HIDE", (c,0,s,0,4096,0,-s,0,c), (x-chunk_x,y,z-chunk_z), 21)
            # Player states 59 and 60 share the rooftop kneel and rise clips.
            motion = disc.read("ANIM/HB_M1S02.ANM")[(903-676)*156:(930-676)*156]
            if len(motion) != 27*156:
                raise ValueError("incomplete classroom key animation")
            key, pixels, colors = classroom_key(disc)
            gutter, gutter_colors = water_atlas(disc, gutter=True)
            for texture, palette in ((pixels, colors), (gutter, gutter_colors)):
                page_info.append((len(pages), 64, len(palettes)//32, 1))
                pages.extend(texture)
                palettes.extend(palette)
            extra += motion + key
        elif room == 38:
            # WorldObject_Init for the Library Reserve Key after the body falls.
            yaw, roll = (int(v*4096/360)*math.tau/4096 for v in (53.2, 5.3))
            c, s, r, t = math.cos(yaw), math.sin(yaw), math.cos(roll), math.sin(roll)
            rotation = tuple(round(v*4096) for v in (c*r, -c*t, s, t, r, 0, -s*r, s*t, c))
            x, y, z = (int(v*4096)>>4 for v in (-60.3184, -0.00732422, 20.23))
            add_model(b"KEY_HIDE", rotation, (x+20480, y, z), 26)
            motion = disc.read("ANIM/HB_M1S03.ANM")[(903-676)*156:(930-676)*156]
            if len(motion) != 27*156:
                raise ValueError("incomplete Library Reserve Key animation")
            key, pixels, colors = library_reserve_key(disc)
            page_info.append((len(pages), 64, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
            extra = motion + key + locker_body_data(disc)
        elif room == 29:
            # Map_WorldObjectsInit places the card with a 46.2-degree yaw.
            angle = int(46.2*4096/360)*math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            x, y, z = (int(v*4096)>>4 for v in (139.199, -0.8753, 99.3733))
            add_model(b"KEY_HIDE", (c,0,s,0,4096,0,-s,0,c), (x-30720,y,z-20480), 16)
            extra, pixels, colors = picture_card(disc)
            page_info.append((len(pages), 64, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
        elif room == 19:
            # WorldObject_PlacementInit places BOLL_HID on the pile.
            x, y, z = (int(v*4096)>>4 for v in (100.124, -1.08, 101.166))
            add_model(b"BOLL_HID", (4096,0,0,0,4096,0,0,0,4096), (x-20480,y,z-20480), 18)
            extra, pixels, colors = rubber_ball(disc)
            page_info.append((len(pages), 64, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
        elif room == 36:
            # MAP1_S03 places the valve and drain plug as separate world objects.
            identity = (4096,0,0,0,4096,0,0,0,4096)
            for name, position, state in ((b"VALVE_HI", (-10.49, -0.7, -12.92), 20),
                                          (b"BALL_HID", (-10.25, 0.2, -17.75), 19)):
                x, y, z = (int(v*4096)>>4 for v in position)
                add_model(name, identity, (x+10240,y,z+10240), state)
            water, water_colors = water_atlas(disc)
            page_info.append((len(pages), 128, len(palettes)//32, 1))
            pages.extend(water)
            palettes.extend(water_colors)
        elif room == 26:
            extra = lobby_pickups(disc) + b"".join(
                prompt_data(disc, n, choices=False, map_bearings=True, otherworld=True) for n in (48, 49)
            )
        elif room == 9:
            extra = medical_pickups(disc)
        elif room == 13:
            # MAP1_S00 and MAP1_S06 place the directory on the corridor desk.
            angle = int(162.6*4096/360)*math.tau/4096
            c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
            x, y, z = (int(v*4096)>>4 for v in (133.294, -0.8614, 19.04))
            add_model(b"PICT00_H", (c,0,s,0,4096,0,-s,0,c), (x-30720,y,z))
        elif room == 12:
            extra = prompt_data(disc, 13, first_floor=True, choices=False)
        elif room == 34:
            # These world objects share the original MAP1_S01 hand position.
            for state, name in enumerate((b"HAND_HID", b"HAND2_HI", b"PANELG_H"), 6):
                add_model(name, (4096,0,0,0,4096,0,0,0,4096), (5324,-256,4992), state)
            pickup, pixels, colors = gold_pickup(disc)
            page_info.append((len(pages), 64, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
            smoke, colors = smoke_atlas(disc)
            page_info.append((len(pages), 32, len(palettes)//32, 2))
            pages.extend(smoke)
            palettes.extend(colors)
            extra = pour_frames(disc) + statue_sound(disc.read("SND/MEP101.VAB")) + pickup
        elif room == 35:
            # Map_WorldObjectsInit places ACID_HID at (-101.2, -1.3, 100.3).
            add_model(b"ACID_HID", (4096,0,0,0,4096,0,0,0,4096), (4812,-333,5196), 5)
            extra, pixels, colors = chemical_pickup(disc)
            page_info.append((len(pages), 64, len(palettes)//32, 1))
            pages.extend(pixels)
            palettes.extend(colors)
    else:
        # Map_WorldObjectsInit and Map_WorldObjectsUpdate, EventFlag_71 set.
        def local(x,y,z):
            return round((x+120)*256), round(y*256), round(z*256)
        identity = (4096,0,0,0,4096,0,0,0,4096)
        add_model(b"FUTA1_HI", identity, local(-98.2798,-0.58,19.93))
        add_model(b"SILVER_H", identity, local(-99,-2.68,23.73), 1)
        angle = math.radians(28.5)
        c, s = round(math.cos(angle)*4096), round(math.sin(angle)*4096)
        add_model(b"SILVER_H", (c,-s,0,0,0,4096,-s,-c,0), local(-98.8,0,22.8), 2)

        extra, texture, clut = silver_pickup(disc)
        page_info.append((len(pages), 64, len(palettes)//32, 1))
        pages.extend(texture)
        palettes.extend(clut)
    # PS1 transparency uses a zero palette word. The DS can key only index 0,
    # so convert the texels and CLUTs together after all textured batches are known.
    for page, (name, size, cluts) in enumerate(scene_textures):
        row_keys = [{idx for idx, color in enumerate(clut) if color == 0} for clut in cluts]
        if room in (4, 10, 11, 17, 25, 28, 37) and name == "SU1FT1":
            # CLUT 4 has unused zero entries after index 10. Its tile and
            # CLUT 0 both use index 1 for transparency.
            offset, width, _, _ = page_info[page]
            for (_, mat, row, flags), quads in groups.items():
                if mat != page or row != 4 or flags & 4:
                    continue
                if any(not (32 <= u < 64 and 192 <= v < 224)
                       for u, v in zip(quads[6::8], quads[7::8], strict=True)):
                    raise ValueError("unexpected SU1FT1 transparent tile coordinates")
            for y in range(192, 224):
                start = offset+y*width//2+16
                if any((b & 15) > 10 or (b >> 4) > 10 for b in pages[start:start+16]):
                    raise ValueError("unexpected SU1FT1 transparent tile indices")
            if row_keys[4] != {1, 11, 12, 13, 14, 15}:
                raise ValueError("unexpected SU1FT1 tile CLUT")
            row_keys[4] = {1}
        indices = set().union(*row_keys)
        if len(indices) > 1:
            indices = set().union(*(row_keys[row] for _, mat, row, flags in groups
                                    if mat == page and not flags & 4))
            if len(indices) > 1:
                rekey_tiles(page, page_info, cluts, groups, pages, palettes)
                continue
        key = next(iter(indices), 0)
        if key:
            offset, _, first, count = page_info[page]
            mask = key | key << 4
            pages[offset:offset+size] = bytes(byte ^ mask for byte in pages[offset:offset+size])
            palettes[first*32:(first+count)*32] = b"".join(
                struct.pack("<16H", *(clut[idx ^ key] for idx in range(16))) for clut in cluts
            )

    chunk_x, chunk_z = struct.unpack_from("<ii", data, 0x54)
    split = 0
    if room in CELL_ASSETS and len(pages) > LIMITS["SceneBankC"]:
        # Bank C retains Harry's skin from 80 KiB onwards.
        split = max(i for i, page in enumerate(page_info) if page[0] <= LIMITS["SceneBankC"])
    flags = (layout or ROOM_NORMALS) | (ROOM_WIDE_VERTICES if wide else 0)
    if sum(map(len, groups.values()))//8 > LIMITS["RoomVertexLimit"]:
        raise ValueError(f"room {room} geometry exceeds vertex capacity")
    local, props = prop_table(pivots, SCHOOL_PROPS, modes)
    return encode(room, flags, split, (chunk_x+5120, chunk_z+5120), page_info, len(groups),
                  pages, palettes, collision_edges(data, room), extra, props,
                  lit_geometry(groups, normals, local), restored=boiler_return)
