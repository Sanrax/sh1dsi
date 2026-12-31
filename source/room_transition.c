#include <nds.h>
#include "room_catalog.h"
#include "room_contract.h"
#include "overlay_table.h"
#include "map_discovery.h"
#include "pickup.h"
#include "otherworld.h"
#include "inspection.h"
#include "arena.h"

// Scripted doors. Ordinary pairs come from SHTR.
// Normals point into the room.
static const Door pairedDoors[] = {
    // MAP0_S00 points 18 and 19. The return side plays a message.
    {OpeningStreet, AlleyEntrance, -233472, 192512, -1, 0, 4096},
    {AlleyEntrance, OpeningStreet, -396492, 1011712, 1, 0, 4096},
    {FirstFloor, SouthHall, 436633, 201113, 1, 0, 3584,
        .lock = {.flag = RestoredEastLatch, .options = DoorUnlatchFromHere | DoorOriginalLatch}},
    {SouthHall, FirstFloor, 612761, 81920, -1, 0, 3584,
        .lock = {.flag = RestoredEastLatch, .options = DoorSilentWhenLocked | DoorOriginalLatch}},
    // MAP1_S06 points 14 and 19. Unlock from the south hall.
    {SouthHall, SchoolLobby, 573440, 75366, 0, 1, 4864,
        .lock = {.flag = RestoredLobbyLatch, .options = DoorUnlatchFromHere}},
    {SchoolLobby, SouthHall, 409600, 95027, 0, -1, 4864,
        .lock = {.flag = RestoredLobbyLatch, .options = DoorSilentWhenLocked}},
    // MAP2_S00 points 45/46 enter MAP1_S00 (events 113/116) or
    // MAP1_S06 (112/110). Only the restored lobby allows travel out.
    // MAP1_S00 points 1/2 instead dispatch inspection events 37/38.
    {SchoolLobby, SchoolStreet, 405913, 67174, 0, 1, 2048,
        .lock = {.flag = SchoolExitWestLatch, .options = DoorUnlatchFromHere | DoorAfterSplitHead}},
    {SchoolStreet, SchoolLobby, -1175552, -740556, 1, 0, 2048,
        .lock = {.flag = SchoolExitWestLatch, .options = DoorClosesAfterGordon}},
    {SchoolLobby, SchoolStreet, 413286, 67174, 0, 1, 2048,
        .lock = {.flag = SchoolExitEastLatch, .options = DoorUnlatchFromHere | DoorAfterSplitHead}},
    {SchoolStreet, SchoolLobby, -1175552, -734003, 1, 0, 2048,
        .lock = {.flag = SchoolExitEastLatch, .options = DoorClosesAfterGordon}},
    // MAP2_S00 points 37–42 connect the alley, yard, house and east street.
    {SchoolStreet, GordonYard, -704512, -597606, -1, 0, 1792},
    {GordonYard, SchoolStreet, 229376, 1564672, 1, 0, 1792},
    {GordonYard, GordonHouse, 267059, 1546240, -1, 0, 2048,
        .lock = {.flag = GordonDoorUnlocked, .key = ItemGordonKey}},
    {GordonHouse, GordonYard, 458342, 1214464, 1, 0, 2048,
        .lock = {.flag = GordonDoorUnlocked, .options = DoorHiddenWhenLocked}},
    {GordonHouse, SchoolStreet, 522240, 1216512, -1, 0, 2048},
    {SchoolStreet, GordonHouse, -584908, -609894, 1, 0, 2048},
    // MAP2_S00 points 105/106 and MAP2_S01 points 5/7.
    {SchoolStreet, BalkanChurch, 147456, -380313, 0, 1, 4096},
    {BalkanChurch, SchoolStreet, 81797, 49971, 0, 1, 4352},
    // MAP2_S00 points 49 and 51.
    {SchoolStreet, BridgeControl, 794624, -385024, -1, 0, 2048},
    {BridgeControl, SchoolStreet, -188006, 1417216, 1, 0, 2048},
    // MAP1_S06 point 5 uses the broken-door event after the basement fight.
    {SouthHall, Courtyard, 573440, 95027, 0, -1, 4864, .fallbackSound = RoomSoundHall,
        .lock = {.options = DoorClosedAfterSplitHead}},
    {Courtyard, SouthHall, -80691, -282214, 0, 1, 4864, .fallbackSound = RoomSoundHall,
        .lock = {.options = DoorClosedAfterSplitHead}},
    // MAP1_S02 points 27/28 are on opposite sides of the stair enclosure.
    {OtherworldEastHall, OtherworldEastLanding, 443187, 194764, 0, 1, 3072,
        .lock = {.flag = LowerEastUnlatched}},
    {OtherworldEastLanding, OtherworldEastHall, 443187, 194560, 0, -1, 3072,
        .lock = {.flag = LowerEastUnlatched, .options = DoorUnlatchFromHere}},
    {OtherworldReception, OtherworldWestHall, 229376, 79052, 1, 0, 2304,
        .lock = {.kind = DoorLockCardSlot}},
    {OtherworldWestHall, OtherworldReception, 255590, 173670, -1, 0, 2304,
        .lock = {.kind = DoorLockCardSlot}},
    // MAP1_S02 points 80 and 56, with a latch on the west-hall side.
    {OtherworldWestHall, OtherworldNorthHall, 255590, 289996, -1, 0, 3584,
        .lock = {.kind = DoorLockWestHall, .options = DoorUnlatchFromHere}},
    {OtherworldNorthHall, OtherworldWestHall, 507494, 784384, 1, 0, 3584,
        .lock = {.kind = DoorLockWestHall}},
    // MAP1_S03 points 34/37 require the library reserve key.
    {OtherworldUpperNorthHall, OtherworldLibraryReserve, -65945, 790937, 0, -1, 2304,
        .lock = {.kind = DoorLockReserve, .key = ItemLibraryReserveKey}},
    {OtherworldLibraryReserve, OtherworldUpperNorthHall, -397312, 560332, 0, 1, 2304,
        .lock = {.kind = DoorLockReserve}},
    {OtherworldUpperEastHall, OtherworldEastClassroomNorth, -197427, 251904, -1, 0, 2304,
        .lock = {.flag = ClassroomExitUnlatched}},
    {OtherworldEastClassroomNorth, OtherworldUpperEastHall, -95027, 387481, 1, 0, 2304,
        .lock = {.flag = ClassroomExitUnlatched, .options = DoorUnlatchFromHere}},
    {OtherworldUpperEastHall, OtherworldEastClassroomNorth, -197427, 294502, -1, 0, 2304,
        .lock = {.flag = ClassroomDoorUnlocked, .key = ItemClassroomKey}},
    {OtherworldEastClassroomNorth, OtherworldUpperEastHall, -95027, 431718, 1, 0, 2304,
        .lock = {.flag = ClassroomDoorUnlocked}},
    // MAP1_S03 points 26/41 and 32/42 latch from the east hall.
    {OtherworldUpperSouthHall, OtherworldUpperEastHall, -42598, 81920, -1, 0, 3584,
        .lock = {.flag = UpperEastSouthUnlatched}},
    {OtherworldUpperEastHall, OtherworldUpperSouthHall, -210534, 201113, 1, 0, 3584,
        .lock = {.flag = UpperEastSouthUnlatched, .options = DoorUnlatchFromHere}},
    {OtherworldUpperNorthHall, OtherworldUpperEastHall, -61030, 784384, -1, 0, 3584,
        .lock = {.flag = UpperEastNorthUnlatched}},
    {OtherworldUpperEastHall, OtherworldUpperNorthHall, -210534, 292864, 1, 0, 3584,
        .lock = {.flag = UpperEastNorthUnlatched, .options = DoorUnlatchFromHere}},
};
_Static_assert((sizeof pairedDoors/sizeof pairedDoors[0]) % 2 == 0, "paired room doors");
enum { PairedDoorCount = sizeof pairedDoors/sizeof pairedDoors[0] };

// Some transitions lead back to a different layout. Keep the arrival
// endpoint explicit so collision and interaction still share one edge.
static const struct { Door door; unsigned arrival; } directedDoors[] = {
    // MAP1_S02 and MAP1_S03 points 81, 9, 58 and 10.
    {{OtherworldWestHall, OtherworldUpperRestroom, 242483, 170393, 1, 0, 2304}, 1},
    {{OtherworldUpperRestroom, OtherworldUpperWestHall, 95313, 81510, -1, 0, 2304}, 2},
    {{OtherworldUpperWestHall, OtherworldRestroom, -408780, 168755, 1, 0, 2304}, 3},
    {{OtherworldRestroom, OtherworldWestHall, 95313, 81510, -1, 0, 2304}, 0},
    // MAP0_S00 points 20, 22 and 21. The original street is no longer accessible.
    {{AlleyEntrance, NightmareAlley, -450560, 918323, 0, 1, 4096}, 5},
    {{NightmareAlley, AlleyDeadEnd, -1105920, 1048576, 0, -1, 4096}, 6},
    {{AlleyDeadEnd, NightmareAlley, -778240, 919142, 0, 1, 4096}, 5}
};
enum { StaticDoorCount = PairedDoorCount + sizeof directedDoors/sizeof directedDoors[0] };
static Door mapDoors[DoorEndLimit];
unsigned roomDoorCount = StaticDoorCount;

const Door *roomDoor(unsigned index)
{
    if (index >= roomDoorCount) return NULL;
    if (index >= StaticDoorCount) return &mapDoors[index-StaticDoorCount];
    return index < PairedDoorCount ? &pairedDoors[index] : &directedDoors[index-PairedDoorCount].door;
}

const Door *roomDoorArrival(unsigned index)
{
    if (index >= roomDoorCount) return NULL;
    if (index >= StaticDoorCount) return &mapDoors[(index-StaticDoorCount) ^ 1];
    return index < PairedDoorCount ? &pairedDoors[index ^ 1] :
           &directedDoors[directedDoors[index-PairedDoorCount].arrival].door;
}

typedef struct {
    int32_t sourceX, sourceZ, arrivalX, arrivalZ;
    uint8_t sourceMap, arrivalMap, flags, heading;
    uint16_t openMark, lockedMark;
} RoomTransition;
_Static_assert(sizeof(RoomTransition) == 24, "room transition format");
enum { TransitionRail = 1, TransitionInward = 2, TransitionRelative = 4,
       TransitionPlacement = TransitionInward | TransitionRelative, TransitionSoundShift = 3 };

static RoomTransition transitions[TransitionLimit];
static unsigned transitionCount;

// A cross-overlay door carries both ends, but the reciprocal transition
// lives in the destination overlay. Resolve the pair before replacing it.
typedef struct {
    uint16_t index;
    uint8_t room, width;
    uint16_t required;
    uint8_t heading, latch;
} DoorEnd;
_Static_assert(sizeof(DoorEnd) == 8, "door link format");
enum { OffsetArrival = 3 }; // Shared arrival point, independent return triggers.

static bool loadMapDoors(FILE *file, unsigned count, unsigned n)
{
    static const int8_t normal[4][2] = {{0,1}, {1,0}, {0,-1}, {-1,0}};
    if ((n & 1) || n > DoorEndLimit) return false;
    for (unsigned i = 0; i < n; i += 2) {
        DoorEnd pair[2];
        if (fread(pair, sizeof pair, 1, file) != 1 ||
            pair[0].index >= count || pair[0].room == pair[1].room) return false;
        const RoomTransition *route = &transitions[pair[0].index];
        bool crossing = route->sourceMap != route->arrivalMap;
        if (crossing ? pair[1].index != UINT16_MAX : pair[1].index >= count) return false;
        bool offset = pair[0].latch == OffsetArrival;
        if (offset != (pair[1].latch == OffsetArrival) || (offset && crossing)) return false;
        for (unsigned j = 0; j < 2; j++) {
            DoorEnd end = pair[j], back = pair[1-j];
            const RoomDescription *info = roomDescription(end.room), *other = roomDescription(back.room);
            if (!end.width || !info || !other || (!offset && (end.heading & 63)) ||
                end.required >= EventFlagLimit || (end.required && end.latch && !offset)) return false;
            const int8_t *axis = normal[end.heading >> 6];
            Door *door = &mapDoors[i+j];
            *door = (Door){end.room, back.room, j ? route->arrivalX : route->sourceX,
                           j ? route->arrivalZ : route->sourceZ, axis[0], axis[1], end.width*256};
            if (offset) {
                // MAP2_S00 events 87-90. Use each side's actual contact
                // for selection and collision, leaving arrival to roomDoorSpawn.
                const RoomTransition *source = &transitions[end.index];
                if (info->overlay != source->sourceMap || other->overlay != source->arrivalMap) return false;
                door->x = source->sourceX;
                door->z = source->sourceZ;
                if (end.heading & 63) door->oblique = end.heading;
            }
            if (end.required)
                door->lock = (DoorLock){.kind = DoorLockEvent, .flag = end.required, .options = DoorHiddenWhenLocked};
            if (offset) continue;
            if (crossing) {
                if (end.latch || info->overlay != (j ? route->arrivalMap : route->sourceMap) ||
                    pair[1].heading != route->heading) return false;
                continue;
            }
            const RoomTransition *out = &transitions[end.index], *in = &transitions[back.index];
            if (info->overlay != out->sourceMap || out->sourceMap != in->arrivalMap ||
                out->sourceX != in->arrivalX || out->sourceZ != in->arrivalZ || end.heading != in->heading ||
                (end.latch && (!out->openMark || out->openMark != in->openMark ||
                               end.latch > 2 || end.latch + back.latch != 3 ||
                               (end.latch == 1) != (out->lockedMark != 0)))) return false;
            if (end.latch) door->lock.options = DoorEventLatch | (end.latch == 2 ? DoorUnlatchFromHere : 0);
            if (info->restored && !other->restored)
                door->lock.options |= DoorClosedAfterSplitHead;
        }
    }
    roomDoorCount = StaticDoorCount + n;
    return true;
}

static bool loadTransitions(FILE *file, OverlayBlock block, MapOverlay overlay)
{
    unsigned count = block.first;
    if (count > TransitionLimit || fseek(file, block.offset, SEEK_SET) ||
        (count && fread(transitions, sizeof *transitions, count, file) != count)) return false;
    for (unsigned i = 0; i < count; i++) {
        const RoomTransition *entry = &transitions[i];
        if (!roomPointValid(entry->sourceX, entry->sourceZ) ||
            !roomPointValid(entry->arrivalX, entry->arrivalZ) ||
            entry->sourceMap != overlay ||
            entry->arrivalMap >= MapOverlayCount ||
            (entry->openMark && !mapMarkValid(entry->openMark)) ||
            (entry->lockedMark && !mapMarkValid(entry->lockedMark)) ||
            (entry->flags >> TransitionSoundShift) >= RoomSoundCount ||
            (entry->flags & TransitionPlacement) == TransitionPlacement)
            return false;
    }
    return true;
}

bool roomLoadTransitions(FILE *file, MapOverlay layout, MapOverlay active)
{
    transitionCount = 0;
    roomDoorCount = StaticDoorCount;
    OverlayTables blocks;
    if (!overlayTablesRead(file, "SHTR", 8, sizeof *transitions, sizeof(DoorEnd), layout, active, &blocks) ||
        !loadTransitions(file, blocks.layout, layout) ||
        !loadMapDoors(file, blocks.layout.first, blocks.layout.second)) return false;
    // Restored layouts keep their physical doors, but use the current
    // overlay's marks, sounds and arrival rules.
    if (active != layout && !loadTransitions(file, blocks.active, active)) {
        roomDoorCount = StaticDoorCount;
        return false;
    }
    transitionCount = blocks.active.first;
    return true;
}

static const RoomTransition *doorTransition(const Door *door, const Door *arrival)
{
    MapOverlay sourceMap = roomOverlay(door->room), arrivalMap = roomOverlay(arrival->room);
    const RoomTransition *match = NULL;
    unsigned matches = 0;
    for (unsigned i = 0; i < transitionCount; i++) {
        const RoomTransition *entry = &transitions[i];
        if (sourceMap != entry->sourceMap || arrivalMap != entry->arrivalMap ||
            door->x != entry->sourceX || door->z != entry->sourceZ) continue;
        if (arrival->x == entry->arrivalX && arrival->z == entry->arrivalZ) return entry;
        match = entry;
        matches++;
    }
    // A destination map point can be offset from the return door.
    return matches == 1 ? match : NULL;
}

unsigned roomDoorMark(const Door *door, const Door *arrival, bool locked)
{
    const RoomTransition *entry = doorTransition(door, arrival);
    if (!entry) return 0;
    return locked ? entry->lockedMark : entry->openMark;
}

RoomSoundPair roomDoorSound(unsigned index)
{
    const Door *door = roomDoor(index);
    if (!door) return RoomSoundCount;
    const RoomTransition *entry = doorTransition(door, roomDoorArrival(index));
    return entry ? entry->flags >> TransitionSoundShift : door->fallbackSound;
}

RoomArrival roomDoorSpawn(RoomId from, const Door *arrival, int x, int z)
{
    for (unsigned i = 0; i < roomDoorCount; i++) {
        const Door *door = roomDoor(i);
        if (door->room != from || roomDoorArrival(i) != arrival) continue;
        const RoomTransition *entry = doorTransition(door, arrival);
        if (!entry) break;
        RoomArrival pose = {entry->arrivalX, entry->arrivalZ, entry->heading*16,
                            entry->flags & TransitionRail ? CameraArrivalRail : CameraArrivalWarp};
        if (entry->flags & TransitionRelative) {
            pose.x += x - door->x;
            pose.z += z - door->z;
        } else if (entry->flags & TransitionInward) {
            pose.x += sinLerp(pose.heading*8)*2/5;
            pose.z += cosLerp(pose.heading*8)*2/5;
        }
        return pose;
    }
    int heading = arrival->nx ? (arrival->nx > 0 ? 1024 : 3072) : (arrival->nz > 0 ? 0 : 2048);
    // Links between separately loaded chunks can keep their inward spawn
    // without claiming a rail when the active overlays have no transition.
    return (RoomArrival){arrival->x + 1638*arrival->nx, arrival->z + 1638*arrival->nz,
                         heading, CameraArrivalWarp};
}

bool roomDoorUnlocked(const DoorLock *lock)
{
    switch (lock->kind) {
    case DoorLockEvent: return gameEvent(&activeGame, lock->flag);
    case DoorLockWestHall: return westLatchUnlocked();
    case DoorLockReserve: return (lockerFlags() & LibraryReserveUnlocked) != 0;
    case DoorLockCardSlot: return slotUnlocked();
    default:
        if ((lock->flag & RestoredDoorFlags) && !arenaCleared())
            return !(lock->options & DoorOriginalLatch) || latchUnlocked();
        return !lock->flag || (schoolDoorFlags() & lock->flag);
    }
}

bool roomDoorAvailable(const Door *door)
{
    const RoomDescription *destination = roomDescription(door->other);
    if (!destination || !destination->asset)
        return false;
    const DoorLock *lock = &door->lock;
    if ((lock->options & DoorAfterSplitHead) && !arenaCleared()) return false;
    if ((lock->options & DoorClosedAfterSplitHead) && arenaCleared()) return false;
    if (lock->kind == DoorLockCardSlot || (lock->options & DoorHiddenWhenLocked))
        return roomDoorUnlocked(lock);
    return true;
}
