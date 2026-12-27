#include <nds.h>
#include <string.h>
#include <sys/stat.h>
#include "room_catalog.h"
#include "room_prop.h"
#include "map_discovery.h"
#include "player.h"
#include "collision.h"
#include "pickup.h"
#include "statue.h"
#include "otherworld.h"
#include "cinematic.h"
#include "church_bell.h"
#include "dahlia.h"
#include "cheryl.h"
#include "cafe.h"
#include "lighting.h"
#include "phone.h"
#include "valve.h"
#include "inspection.h"
#include "locker_body.h"
#include "boiler_gate.h"
#include "shotgun_stall.h"
#include "arena.h"
#include "split_head.h"
#include "enemy.h"
#include "vram_layout.h"
#include "sector_index.h"

typedef struct {
    uint32_t offset;
    uint16_t width, firstPalette;
    uint32_t palettes;
} Page;

typedef struct {
    uint8_t state, page, palette, flags;
    uint32_t quads;
} Batch;
enum { BatchLayerShift = 3 };
// Ranks of func_800571D0's OT offsets (2, 0, 4, 33, 66, 99) relative
// to normal. Use one DSi W step per rank to retain physical occlusion.
static const int8_t layerRank[] = {0, -1, 1, 2, 3, 4};

_Static_assert(sizeof(LitPoint) == 10 && sizeof(LitCorner) == 4, "lit room vertex layout");

static struct {
    char magic[4];
    uint16_t pages, batches;
    uint32_t textureBytes, paletteBytes;
} header;
static Page pages[7], skin;
enum { RoomEdgeHeights = 1, RoomFloorPlanes = 2, RoomWideVertices = 4, RoomGroundPlanes = 8, RoomBoilerEvent = 16, RoomDoorNotice = 32, RoomLadderAscent = 64, RoomNormals = 128 };
static RoomId current = MusicRoom;
static RoomOrigin currentOrigin = {-100*4096, 20*4096};
static bool wideGeometry;
static unsigned gutterFrame;

// Scripted doors and cross-overlay routes. Ordinary pairs come from SHTR.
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
    // MAP1_S06 points 1/2 and MAP2_S00 points 48/49.
    {SchoolLobby, SchoolStreet, 405913, 67174, 0, 1, 2048,
        .lock = {.flag = SchoolExitWestLatch, .options = DoorUnlatchFromHere}},
    {SchoolStreet, SchoolLobby, -1175552, -740556, 1, 0, 2048,
        .lock = {.flag = SchoolExitWestLatch, .options = DoorClosesAfterGordon}},
    {SchoolLobby, SchoolStreet, 413286, 67174, 0, 1, 2048,
        .lock = {.flag = SchoolExitEastLatch, .options = DoorUnlatchFromHere}},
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
static Door mapDoors[160];
unsigned roomDoorCount = StaticDoorCount;

const Door *roomDoor(unsigned index)
{
    if (index >= StaticDoorCount) return &mapDoors[index-StaticDoorCount];
    return index < PairedDoorCount ? &pairedDoors[index] : &directedDoors[index-PairedDoorCount].door;
}

const Door *roomDoorArrival(unsigned index)
{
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

static RoomTransition transitions[256];
static unsigned transitionCount;

// Each link references a transition and its reciprocal arrival. The
// reverse heading gives the inward normal on this side of the doorway.
static bool loadMapDoors(FILE *file, unsigned count)
{
    static const int8_t normal[4][2] = {{0,1}, {1,0}, {0,-1}, {-1,0}};
    uint16_t n;
    if (fread(&n, sizeof n, 1, file) != 1 || !n || (n & 1) || n > sizeof mapDoors/sizeof *mapDoors)
        return false;
    for (unsigned i = 0; i < n; i += 2) {
        struct { uint16_t index; uint8_t room, extent; } pair[2];
        if (fread(pair, sizeof pair, 1, file) != 1 ||
            pair[0].index >= count || pair[1].index >= count || pair[0].room == pair[1].room)
            return false;
        for (unsigned j = 0; j < 2; j++) {
            const RoomTransition *out = &transitions[pair[j].index], *in = &transitions[pair[1-j].index];
            const RoomDescription *info = roomDescription(pair[j].room);
            const RoomDescription *other = roomDescription(pair[1-j].room);
            unsigned width = pair[j].extent & 63, latch = pair[j].extent >> 6;
            if (!width || !info || !other || info->overlay != out->sourceMap || out->sourceMap != in->arrivalMap ||
                out->sourceX != in->arrivalX || out->sourceZ != in->arrivalZ || (in->heading & 63) ||
                (latch && (!out->openMark || out->openMark != in->openMark ||
                           latch > 2 || latch + (pair[1-j].extent >> 6) != 3 ||
                           (latch == 1) != (out->lockedMark != 0)))) return false;
            const int8_t *axis = normal[in->heading >> 6];
            Door *door = &mapDoors[i+j];
            *door = (Door){pair[j].room, pair[1-j].room, out->sourceX, out->sourceZ,
                           axis[0], axis[1], width*256, .fallbackSound = RoomSoundNone};
            if (latch) door->lock.options = DoorEventLatch | (latch == 2 ? DoorUnlatchFromHere : 0);
            if (info->restored && !other->restored)
                door->lock.options |= DoorClosedAfterSplitHead;
        }
    }
    if (fgetc(file) != EOF || ferror(file)) return false;
    roomDoorCount = StaticDoorCount + n;
    return true;
}

bool roomLoadTransitions(FILE *file)
{
    char magic[4];
    uint16_t version, count;
    transitionCount = 0;
    roomDoorCount = StaticDoorCount;
    if (fread(magic, 1, 4, file) != 4 || memcmp(magic, "SHTR", 4) ||
        fread(&version, sizeof version, 1, file) != 1 || version != 5 ||
        fread(&count, sizeof count, 1, file) != 1 || !count || count > sizeof transitions/sizeof transitions[0] ||
        fread(transitions, sizeof transitions[0], count, file) != count)
        return false;
    for (unsigned i = 0; i < count; i++) {
        const RoomTransition *entry = &transitions[i];
        if (entry->sourceMap >= MapOverlayCount ||
            entry->arrivalMap >= MapOverlayCount ||
            (entry->openMark && !mapMarkValid(entry->openMark)) ||
            (entry->lockedMark && !mapMarkValid(entry->lockedMark)) ||
            (entry->flags >> TransitionSoundShift) >= RoomSoundCount ||
            (entry->flags & TransitionPlacement) == TransitionPlacement)
            return false;
    }
    if (!loadMapDoors(file, count)) return false;
    transitionCount = count;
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
    if (!destination || !destination->asset || (destination->afterSplitHead && !arenaCleared()))
        return false;
    const DoorLock *lock = &door->lock;
    if ((lock->options & DoorClosedAfterSplitHead) && arenaCleared()) return false;
    if (lock->kind == DoorLockCardSlot || (lock->options & DoorHiddenWhenLocked))
        return roomDoorUnlocked(lock);
    return true;
}

RoomId roomCurrent(void) { return current; }
RoomOrigin roomOrigin(void) { return currentOrigin; }

static bool hasRotors;

void roomTick(void)
{
    if (current == OtherworldCourtyard && (roofDrainFlags() & RoofKeyFlushed))
        gutterFrame++;
    if (hasRotors) roomPropTick();
}

static RoomOrigin fixedRoomOrigin(RoomId room)
{
    switch (room) {
    case MusicRoom: return (RoomOrigin){-100*4096, 20*4096};
    case EquipmentRoom: return (RoomOrigin){-100*4096, 100*4096};
    case UpperNorthHall: return (RoomOrigin){-20*4096, 180*4096};
    case ChemistryLab: return (RoomOrigin){-60*4096, 100*4096};
    case FirstFloor: return (RoomOrigin){100*4096, 60*4096};
    case Infirmary: return (RoomOrigin){60*4096, 140*4096};
    case NorthHall: return (RoomOrigin){140*4096, 180*4096};
    default: return (RoomOrigin){0, 0};
    }
}

enum { MaxBatches = 128, MaxRoomVertices = 11000, ChunkQuads = 32 };
enum { MaxStreetVertices = 24000, StreetChunkQuads = 16 };
enum { MaxChunks = MaxStreetVertices/(4*StreetChunkQuads) + MaxBatches };
typedef struct {
    int16_t bounds[6]; // Minimum XYZ, then maximum XYZ.
    uint16_t words;
} GeometryChunk;
_Static_assert(sizeof(GeometryChunk) == 14, "packed sector chunk layout");

typedef struct {
    int64_t offset;
    int32_t normal[3];
    uint8_t corner[3];
} ClipPlane;

static Batch batches[MaxBatches];
static GeometryChunk chunks[MaxChunks];
static bool visibleChunks[MaxChunks], visibilityValid;
static int visibilityMatrix[16];
static unsigned batchWords[MaxBatches];
static uint32_t *geometry;
static LitCorner *litGeometry;
static LitPoint *lightPoints;
static uint16_t *lightColors;
static uint16_t lightCount;
typedef struct {
    PropPose pose;
    uint16_t first, count;
    bool present, visible, itemPalette, emissive;
} RoomPart;
static RoomPart parts[RoomPartCount];
static bool roofWater, courtyardGutter;

static bool loadParts(RoomInput *input)
{
    uint16_t count;
    if (roomRead(&count, sizeof count, 1, input) != 1 || count >= RoomPartCount) return false;
    memset(parts, 0, sizeof parts);
    parts[StaticBatch].present = true;
    for (unsigned i = 0; i < count; i++) {
        struct { uint8_t state, mode; int16_t pivot[3]; } prop;
        if (roomRead(&prop, sizeof prop, 1, input) != 1 ||
            (prop.mode && prop.mode != 2) ||
            prop.state >= RoomPartCount || parts[prop.state].present) return false;
        RoomPart *part = &parts[prop.state];
        part->present = true;
        part->emissive = prop.mode == 2;
        for (int j = 0; j < 3; j++) part->pose.pivot[j] = prop.pivot[j];
    }
    hasRotors = parts[LobbyNearFanBatch].present || parts[LobbyFarFanBatch].present || parts[WheelchairBatch].present;
    return true;
}

static bool upload(RoomInput *input, void *vram, unsigned size)
{
    if (!size) return true;
    if (input->next) {
        if ((size_t)(input->end-input->next) < size || ((uintptr_t)input->next & 3)) return false;
        DC_FlushRange(input->next, size);
        dmaCopy(input->next, vram, size);
        input->next += size;
        return true;
    }
    // FAT reads may use byte stores. Stage before writing to halfword-only VRAM.
    uint32_t buf[512];
    for (unsigned pos = 0; pos < size;) {
        unsigned n = size-pos < sizeof buf ? size-pos : sizeof buf;
        if (roomRead(buf, 1, n, input) != n)
            return false;
        memcpy((uint8_t *)vram + pos, buf, n);
        pos += n;
    }
    return true;
}

static bool loadLitGeometry(RoomInput *input, LitCorner *vertices, unsigned count, unsigned state, GeometryChunk **chunk)
{
    if (roomRead(vertices, sizeof *vertices, count, input) != count) return false;
    for (unsigned i = 0; i < count; i++)
        if (vertices[i].point >= lightCount || lightPoints[vertices[i].point].state != state) return false;
    for (unsigned i = 0; i < count;) {
        GeometryChunk *part = (*chunk)++;
        unsigned size = count-i < 4*ChunkQuads ? count-i : 4*ChunkQuads;
        unsigned end = i+size;
        const LitPoint *first = &lightPoints[vertices[i].point];
        part->bounds[0] = part->bounds[3] = first->x;
        part->bounds[1] = part->bounds[4] = first->y;
        part->bounds[2] = part->bounds[5] = first->z;
        part->words = size;
        for (; i < end; i++) {
            const LitPoint *v = &lightPoints[vertices[i].point];
            if (v->x < part->bounds[0]) part->bounds[0] = v->x;
            if (v->x > part->bounds[3]) part->bounds[3] = v->x;
            if (v->y < part->bounds[1]) part->bounds[1] = v->y;
            if (v->y > part->bounds[4]) part->bounds[4] = v->y;
            if (v->z < part->bounds[2]) part->bounds[2] = v->z;
            if (v->z > part->bounds[5]) part->bounds[5] = v->z;
        }
    }
    return true;
}

static bool loadStreetGeometry(RoomInput *input, long bytes, RoomId room)
{
    struct { uint32_t chunks, words; } count;
    if (bytes < (long)sizeof count || roomRead(&count, sizeof count, 1, input) != 1 ||
        !count.chunks || count.chunks > MaxChunks ||
        !count.words || count.words > 7*MaxStreetVertices/2 ||
        (size_t)bytes != sizeof count + header.batches*sizeof(Batch) +
                        count.chunks*sizeof(GeometryChunk) + count.words*sizeof(uint32_t) ||
        roomRead(batches, sizeof(Batch), header.batches, input) != header.batches ||
        roomRead(chunks, sizeof(GeometryChunk), count.chunks, input) != count.chunks)
        return false;
    unsigned part = 0, words = 0, quads = 0;
    for (unsigned i = 0; i < header.batches; i++) {
        const Batch *b = &batches[i];
        bool churchItem = room == BalkanChurch && (b->state == FlaurosBatch || b->state == DrawbridgeKeyBatch);
        bool bridge = (room == SchoolStreet || room == BridgeControl) && b->state == DrawbridgeSpanBatch;
        if ((b->state != StaticBatch && !churchItem && !bridge) || b->page >= header.pages ||
            b->palette >= pages[b->page].palettes || (b->flags >> BatchLayerShift) >= sizeof layerRank/sizeof *layerRank ||
            !b->quads || b->quads > MaxStreetVertices/4-quads)
            return false;
        if (!parts[b->state].present) return false;
        quads += b->quads;
        unsigned parts = (b->quads+StreetChunkQuads-1)/StreetChunkQuads;
        if (parts > count.chunks-part) return false;
        unsigned begin = words;
        for (unsigned n = b->quads; n; ) {
            unsigned q = n < StreetChunkQuads ? n : StreetChunkQuads;
            unsigned w = chunks[part++].words;
            if (w < 10*q+1 || w > 14*q || w > count.words-words)
                return false;
            words += w;
            n -= q;
        }
        batchWords[i] = words-begin;
    }
    if (part != count.chunks || words != count.words) return false;
    size_t size = words*sizeof *geometry;
    uint32_t *commands = realloc(geometry, size);
    if (!commands) return false;
    geometry = commands;
    if (roomRead(geometry, sizeof *geometry, words, input) != words) return false;
    DC_FlushRange(geometry, size);
    return true;
}

static long roomFileSize(FILE *file, long position)
{
    // An end seek discards read-ahead and can restart FAT reads mid-sector.
    struct stat info;
    int fd = fileno(file);
    if (fd >= 0 && fstat(fd, &info) == 0 && S_ISREG(info.st_mode))
        return info.st_size;
    if (fseek(file, 0, SEEK_END)) return -1;
    long size = ftell(file);
    return fseek(file, position, SEEK_SET) ? -1 : size;
}

static bool loadRoom(FILE *file, RoomId room, bool scenery, long sectionEnd, const uint8_t *memory)
{
    RoomInput input = {file, memory, memory ? memory+sectionEnd : NULL};
    const RoomDescription *info = roomDescription(room);
    if (!info || !info->asset || roomRead(&header, sizeof header, 1, &input) != 1)
        return false;
    bool music = room == MusicRoom;
    bool street = info->storage != RoomFlat;
    bool restoredBoiler = room == BoilerRoom && arenaCleared();
    const char *format = restoredBoiler ? "SHMA" : info->format ? info->format : "SHM2";
    bool heightCylinders = street && !memcmp(header.magic, "SHMF", 4);
    if (street ? (!heightCylinders && memcmp(header.magic, "SHME", 4)) : memcmp(header.magic, format, 4))
        return false;
    bool streamed = street || !memcmp(format, "SHM", 3);
    bool locker = room == OtherworldLockerRoom;
    bool roof = room == SchoolRooftop;
    bool classroomKey = room == OtherworldCourtyard;
    bool basementItems = room == OtherworldBasementStorage;
    bool shotgun = room == OtherworldMensRestroom;
    bool boilerGate = room == OtherworldBoilerRoom;
    bool arena = room == SplitHeadArena;
    bool lobby = room == OtherworldLobby;
    bool pictureCard = room == NorthClassroom;
    bool rubberBall = room == OtherworldStorage;
    RoomId streamRoom = info->sharedLayout ? info->sharedLayout : room;
    struct { uint8_t room, flags; uint16_t pageSplit; } layout = {0};
    if (streamed && (roomRead(&layout, sizeof layout, 1, &input) != 1 ||
                     layout.room != streamRoom || (street && !layout.pageSplit) ||
                     (street && (layout.flags & ~RoomNormals) != RoomEdgeHeights) ||
                     (layout.flags & ~(RoomEdgeHeights | RoomFloorPlanes | RoomWideVertices | RoomGroundPlanes | RoomBoilerEvent | RoomDoorNotice | RoomLadderAscent | RoomNormals)) ||
                     (!street && !(layout.flags & RoomNormals)) ||
                     (restoredBoiler && layout.flags != RoomNormals) ||
                     ((layout.flags & RoomLadderAscent) && room != TowerPassage) ||
                     ((layout.flags & RoomDoorNotice) && room != ClockTower) ||
                     ((layout.flags & RoomBoilerEvent) && room != BoilerRoom) ||
                     ((layout.flags & RoomGroundPlanes) && !(layout.flags & RoomFloorPlanes))))
        return false;
    RoomOrigin origin;
    if (streamed) {
        int32_t q8[2];
        // Allow room for signed Q12 translations and local wall coordinates.
        const int limit = INT32_MAX/32;
        if (roomRead(q8, sizeof q8, 1, &input) != 1 ||
            q8[0] < -limit || q8[0] > limit || q8[1] < -limit || q8[1] > limit)
            return false;
        origin = (RoomOrigin){16*q8[0], 16*q8[1]};
    } else {
        origin = fixedRoomOrigin(room);
    }
    EdgeLayout edgeLayout = streamed || room == FirstFloor ? CountedEdges : FixedEdges;
    if (heightCylinders)
        edgeLayout = HeightEdgesAndCylinders;
    else if (layout.flags & RoomEdgeHeights)
        edgeLayout = HeightEdges;
    FloorLayout floorLayout = NoFloorData;
    if (layout.flags & RoomFloorPlanes)
        floorLayout = layout.flags & RoomGroundPlanes ? CountedGroundPlanes : CountedFloorPlanes;
    bool boiler = (layout.flags & RoomBoilerEvent) != 0;
    bool medical = room == Infirmary;
    bool chemical = room == EquipmentRoom;
    bool pour = room == ChemistryLab;
    enum { KeyTileBytes = 64*64/2, SmokeTileBytes = 32*128, SupplyTileBytes = 64*128/2,
           WaterTileBytes = 128*128/2, GutterTileBytes = 64*128/2 };
    bool phoneRoom = room == TeachersNorth;
    unsigned itemPages = pour || classroomKey ? 2 :
                         chemical || medical || lobby || pictureCard || rubberBall || phoneRoom ||
                         roof || locker || restoredBoiler || basementItems || shotgun || arena ? 1 : 0;
    unsigned itemBytes = classroomKey ? KeyTileBytes+GutterTileBytes : pour ? KeyTileBytes+SmokeTileBytes :
                         (chemical || pictureCard || rubberBall || phoneRoom || locker || restoredBoiler || shotgun) ? KeyTileBytes :
                         medical || basementItems ? 64*256/2 : lobby ? SupplyTileBytes : roof || arena ? WaterTileBytes : 0;
    unsigned itemOffset = TextureBankBytes-itemBytes;
    if (header.textureBytes < itemBytes) return false;
    unsigned sceneBytes = header.textureBytes - itemBytes;
    if (header.pages <= itemPages) return false;
    unsigned scenePages = streamed ? header.pages-itemPages :
                          room == UpperNorthHall || pour ? 2 : 3;
    if ((music ? header.pages != 4 :
         (header.pages != scenePages + itemPages || !playerReady() ||
          (!layout.pageSplit && sceneBytes > skin.offset) || header.paletteBytes > skin.firstPalette*(unsigned)TexturePaletteBytes)) ||
        !header.pages || header.pages > (street ? sizeof pages/sizeof pages[0] : 5) ||
        (layout.pageSplit && (header.pages <= layout.pageSplit || itemPages)) ||
        header.batches > MaxBatches || !header.batches ||
        header.textureBytes > (street ? 2u : 1u)*TextureBankBytes || (header.textureBytes & 7) ||
        header.paletteBytes > EffectFirstPalette*TexturePaletteBytes || (header.paletteBytes % TexturePaletteBytes) ||
        roomRead(pages, sizeof(Page), header.pages, &input) != header.pages)
        return false;
    if (info->pickups &&
        (itemPages || skin.offset + 256*256/2 + 2048 > FieldItemOffset)) return false;
    unsigned bankSplit = layout.pageSplit ? pages[layout.pageSplit].offset : sceneBytes;
    if (layout.pageSplit && (bankSplit > skin.offset || bankSplit > sceneBytes ||
                   sceneBytes-bankSplit > (room == BalkanChurch ? ChurchItemOffset : TextureBankBytes))) return false;
    for (unsigned i = 0; i < header.pages; i++) {
        const Page *p = &pages[i];
        bool atlas = itemPages && i >= scenePages;
        bool smoke = pour && i == scenePages+1;
        bool squareAtlas = (roof || arena) && atlas;
        bool gutter = classroomKey && i == scenePages+1;
        if (atlas && (p->width != (smoke ? 32 : squareAtlas ? 128 : 64) ||
            p->offset != sceneBytes+((smoke || gutter) ? KeyTileBytes : 0) ||
            p->palettes != (smoke || lobby ? 2u : medical ? 4u : basementItems ? 3u : 1u)))
            return false;
        unsigned limit = i < layout.pageSplit ? bankSplit :
                         atlas ? header.textureBytes : sceneBytes;
        unsigned pageBytes = smoke ? SmokeTileBytes : squareAtlas ? WaterTileBytes : gutter ? GutterTileBytes : atlas && lobby ? SupplyTileBytes :
                             atlas && !medical && !basementItems ? KeyTileBytes : p->width*128u;
        if ((!atlas && p->width != 128 && p->width != 256) || (p->offset & 7) ||
            (layout.pageSplit && i >= layout.pageSplit && p->offset < bankSplit) ||
            p->offset > limit || pageBytes > limit-p->offset ||
            p->firstPalette > header.paletteBytes/TexturePaletteBytes ||
            p->palettes > header.paletteBytes/TexturePaletteBytes - p->firstPalette)
            return false;
    }
    // On Continue, the saved room will provide its own scenery textures.
    unsigned textureStart = !scenery ? pages[3].offset : 0;
    if (textureStart > bankSplit || (textureStart && fseek(file, textureStart, SEEK_CUR))) return false;
    vramSetBankC(VRAM_C_LCD);
    vramSetBankE(VRAM_E_LCD);
    if (!upload(&input, (uint8_t *)VRAM_C + textureStart, bankSplit-textureStart)) return false;
    if (layout.pageSplit) {
        vramSetBankD(VRAM_D_LCD);
        if (!upload(&input, VRAM_D, sceneBytes-bankSplit)) return false;
        for (unsigned i = layout.pageSplit; i < header.pages; i++)
            pages[i].offset += TextureBankBytes-bankSplit;
        vramSetBankD(VRAM_D_TEXTURE_SLOT1);
    }
    if (itemPages) {
        // Keep Harry and his silver pickup resident in texture bank C.
        if (skin.offset + 256*256/2 + 2048 > itemOffset ||
            !upload(&input, (uint8_t *)VRAM_C + itemOffset, itemBytes)) return false;
        for (unsigned i = scenePages; i < header.pages; i++) pages[i].offset += itemOffset-sceneBytes;
    }
    if (!upload(&input, VRAM_E, header.paletteBytes)) return false;
    bool shaded = !street || (layout.flags & RoomNormals);
    if (scenery && shaded) {
        // Item close-ups, effects and Harry use their original palettes.
        unsigned bytes = scenePages < header.pages ?
                         pages[scenePages].firstPalette*TexturePaletteBytes : header.paletteBytes;
        lightingScenePalette((uint16_t *)VRAM_E, bytes/2);
    }
    if (music) {
        // Keep actor CLUTs above the largest streamed scenery palette.
        // The music room file also has item data directly after its skin.
        skin = pages[3];
        if (skin.palettes != HarryPaletteRows || skin.firstPalette + skin.palettes > HarryFirstPalette ||
            skin.firstPalette + skin.palettes > header.paletteBytes/TexturePaletteBytes)
            return false;
        memcpy((uint8_t *)VRAM_E + HarryFirstPalette*TexturePaletteBytes,
               (uint8_t *)VRAM_E + skin.firstPalette*TexturePaletteBytes, skin.palettes*TexturePaletteBytes);
        skin.firstPalette = HarryFirstPalette;
    }
    vramSetBankC(VRAM_C_TEXTURE_SLOT0);
    vramSetBankE(VRAM_E_TEX_PALETTE);
    roofWater = roof;
    courtyardGutter = classroomKey;
    gutterFrame = 0;
    if (!collisionLoad(&input, room, edgeLayout, floorLayout, origin)) return false;
    if (room == FirstFloor && !latchLoad(file)) return false;
    if (boiler && !boilerLoad(file)) return false;
    if ((layout.flags & RoomDoorNotice) && !towerDoorLoad(file)) return false;
    if (room == TowerPassage && !playerLoadLadder(file, layout.flags & RoomLadderAscent)) return false;
    if (room == OtherworldCourtyard && !playerLoadGesture(file, 47, 89, 10)) return false;
    if (classroomKey && (!playerLoadDrainAnimation(file) ||
        !pickupLoad(file, ClassroomKey, itemOffset, pages[scenePages].firstPalette)))
        return false;
    if (locker && (!playerLoadDrainAnimation(file) ||
        !pickupLoad(file, LibraryReserveKey, itemOffset, pages[scenePages].firstPalette) ||
        !lockerBodyLoad(file))) return false;
    if (restoredBoiler && (!playerLoadDrainAnimation(file) ||
        !pickupLoad(file, GordonKey, itemOffset, pages[scenePages].firstPalette))) return false;
    if (boilerGate && (!boilerGateLoad(file) || !arenaLoadLift(file))) return false;
    if (arena && (header.pages != 4 || !arenaLoad(file))) return false;
    if (basementItems && (!pickupLoad(file, BasementAmpoule, itemOffset, pages[scenePages].firstPalette) ||
                         !pickupLoad(file, BasementShells, itemOffset, pages[scenePages].firstPalette+1)))
        return false;
    if (shotgun && (!playerLoadShotgunAnimation(file) ||
                    !pickupLoad(file, RestroomShotgun, itemOffset, pages[scenePages].firstPalette)))
        return false;
    if (music && (skin.width != 256 || !playerLoad(file) ||
                  header.textureBytes < 2048 || header.paletteBytes < 32 ||
                  !pickupLoad(file, SilverMedallion, header.textureBytes-2048, header.paletteBytes/32-1)))
        return false;
    if (medical && (!pickupLoad(file, HealthDrink, itemOffset, pages[scenePages].firstPalette+1) ||
                    !pickupLoad(file, FirstAidKit, itemOffset, pages[scenePages].firstPalette)))
        return false;
    if (lobby && (!pickupLoad(file, LobbyKit, itemOffset, pages[scenePages].firstPalette) ||
                  !pickupLoad(file, LobbyBullets, itemOffset, pages[scenePages].firstPalette+1) ||
                  !lobbyFanLoad(file)))
        return false;
    if (pictureCard && (!pickupLoad(file, PictureCard, itemOffset, pages[scenePages].firstPalette) ||
                        !pickupLoadScatteredCards(file)))
        return false;
    if (rubberBall && !pickupLoad(file, RubberBall, itemOffset, pages[scenePages].firstPalette))
        return false;
    if (chemical && (!pickupLoad(file, Chemical, itemOffset, pages[scenePages].firstPalette) ||
                     !pickupLoadEmptyShelf(file)))
        return false;
    if (pour && (!playerLoadPour(file) ||
                 !statueLoad(file, pages[scenePages+1].offset, pages[scenePages+1].firstPalette) ||
                 !pickupLoad(file, GoldMedallion, itemOffset, pages[scenePages].firstPalette) ||
                 !pickupLoadEmptyHand(file)))
        return false;

    // Continue reads only the shared player and pickup data here.
    if (!scenery) return true;
    if (!loadParts(&input)) return false;
    free(lightPoints);
    free(lightColors);
    lightPoints = NULL;
    lightColors = NULL;
    if (shaded) {
        if (roomRead(&lightCount, sizeof lightCount, 1, &input) != 1 ||
            !lightCount || lightCount > MaxRoomVertices)
            return false;
        lightPoints = malloc(lightCount*sizeof *lightPoints);
        lightColors = malloc(lightCount*sizeof *lightColors);
        if (!lightPoints || !lightColors ||
            roomRead(lightPoints, sizeof *lightPoints, lightCount, &input) != lightCount)
            return false;
        for (unsigned i = 0; i < lightCount; i++) {
            unsigned state = lightPoints[i].state;
            if (state >= RoomPartCount || !parts[state].present ||
                (i && state < lightPoints[i-1].state)) return false;
            RoomPart *part = &parts[state];
            if (!part->count) part->first = i;
            part->count++;
            if (part->emissive) lightColors[i] = RGB15(31,31,31);
        }
    }

    // Derive the command buffer size from the validated on-card vertex count.
    long start = memory ? input.next-memory : ftell(file);
    if (start < 0) return false;
    long endOfFile = sectionEnd ? sectionEnd : roomFileSize(file, start);
    if (!shaded) {
        if (!loadStreetGeometry(&input, endOfFile-start, room)) return false;
        free(litGeometry);
        litGeometry = NULL;
        visibilityValid = wideGeometry = false;
        currentOrigin = origin;
        current = room;
        return true;
    }
    long batchHeaders = header.batches * sizeof(Batch);
    if (endOfFile < start || endOfFile-start < batchHeaders) return false;
    long bytes = endOfFile - start - batchHeaders;
    unsigned maxVerts = street ? MaxStreetVertices : streamed ? MaxRoomVertices :
                        music ? 6144 : 8192;
    size_t stride = sizeof(LitCorner);
    if (bytes <= 0 || bytes > maxVerts*(long)stride || bytes % (4*stride))
        return false;
    unsigned pos = 0, total = bytes / stride;
    free(geometry);
    geometry = NULL;
    free(litGeometry);
    litGeometry = malloc(total*sizeof *litGeometry);
    if (!litGeometry) return false;
    unsigned maxState = street ? RoomPartCount-1 : restoredBoiler ? GordonKeyBatch : arena ? ArenaWheelBatch :
                        boilerGate ? BoilerLiftBatch : shotgun ? RestroomShotgunBatch :
                        basementItems ? BasementSpareShellsBatch : locker ? LibraryReserveKeyBatch :
                        classroomKey ? ClassroomKeyBatch : roof ? RoofValveBatch :
                        rubberBall ? RubberBallBatch : phoneRoom ? PhoneDeskBatch :
                        pictureCard ? PictureCardBatch : lobby ? LobbyFarFanBatch :
                        boiler ? BoilerGlowBatch : pour ? GoldAtHandBatch : chemical ? ChemicalBatch :
                        medical ? KitBatch : music ? FallenSilverBatch : StaticBatch;
    GeometryChunk *chunk = chunks;
    for (unsigned i = 0; i < header.batches; i++) {
        Batch *b = &batches[i];
        if (roomRead(b, sizeof *b, 1, &input) != 1 || b->page >= header.pages ||
            b->state > maxState || (b->flags >> BatchLayerShift) >= sizeof layerRank/sizeof *layerRank || (!streamed && (b->flags & 4)) ||
            b->palette >= pages[b->page].palettes ||
            ((chemical || pour || phoneRoom || rubberBall || roof || classroomKey || locker) && b->page >= scenePages) ||
            (rubberBall && b->state != StaticBatch && b->state != RubberBallBatch) ||
            (phoneRoom && b->state != StaticBatch && b->state != PhoneDeskBatch) ||
            (roof && b->state != StaticBatch && b->state != RoofBallBatch && b->state != RoofValveBatch) ||
            (classroomKey && b->state != StaticBatch && b->state != ClassroomKeyBatch) ||
            (restoredBoiler && (b->page >= scenePages || (b->state != StaticBatch && b->state != GordonKeyBatch))) ||
            (locker && b->state != StaticBatch && b->state < LockerLeavesBatch) ||
            b->quads > (total-pos)/4)
            return false;
        if (!loadLitGeometry(&input, litGeometry+pos, 4*b->quads, b->state, &chunk)) return false;
        if (!parts[b->state].present) return false;
        if (b->page >= scenePages) parts[b->state].itemPalette = true;
        batchWords[i] = 4*b->quads;
        pos += 4*b->quads;
    }
    if (pos != total) return false;
    visibilityValid = false;
    currentOrigin = origin;
    current = room;
    wideGeometry = streamed ? (layout.flags & RoomWideVertices) != 0 :
                   room == FirstFloor || room == NorthHall;
    return true;
}

static SectorStream stream;

void roomStreamRelease(void) { sectorStreamClose(&stream); }
bool roomStreaming(void) { return stream.file != NULL; }

bool roomLoad(FILE *file, RoomId room, int x, int z)
{
    roomStreamRelease();
    const RoomDescription *info = roomDescription(room);
    MapOverlay map = roomOverlay(room);
    if (!info || !lightingEnter(map, roomEnvironmentPair(info), info->lightOrigin)) {
        fclose(file);
        return false;
    }
    particlesEnter(environmentForMap(map), &info->snow);
    if (roomEntryScene(current, room) == RoomSceneOtherworldIntro) lightingReset(true);
    RoomStorage storage = info->storage;
    if (storage == RoomFlat) {
        bool ok = loadRoom(file, room, true, 0, NULL);
        fclose(file);
        return ok;
    }
    long end = sectorStreamOpen(&stream, file, roomFileSize(file, 0), x, z, storage == RoomStreamed);
    bool ok = end > 0 && loadRoom(file, room, true, end, NULL);
    if (!ok || storage != RoomStreamed) roomStreamRelease();
    return ok;
}

// The rasterizer keeps drawing the submitted polygons until the next
// geometry swap. Never let it show them with the next sector's textures.
static bool holdingFrame;

static void releaseFrame(void)
{
    swiWaitForVBlank();
    REG_DISPCNT = (REG_DISPCNT & ~DISPLAY_MODE_MASK) | DISPLAY_MODE_NORMAL;
    vramSetBankA(VRAM_A_MAIN_BG);
    holdingFrame = false;
}

int roomStreamUpdate(int x, int z)
{
    const CameraVector *center = cinematicStreamCenter();
    int ready = center ? sectorStreamFocus(&stream, center->x, center->z) : sectorStreamRead(&stream, x, z);
    if (ready <= 0) return ready;
    // Bank A is available for display capture between bitmap overlays.
    if (REG_DISPCNT & (DISPLAY_BG2_ACTIVE | DISPLAY_BG3_ACTIVE)) return 0;
    if (REG_VCOUNT < 192 || REG_VCOUNT >= 258) swiWaitForVBlank();
    vramSetBankA(VRAM_A_LCD);
    REG_DISPCAPCNT = DCAP_ENABLE | DCAP_SIZE(DCAP_SIZE_256x192) |
                     DCAP_BANK(DCAP_BANK_VRAM_A) | DCAP_SRC_A(DCAP_SRC_A_COMPOSITED);
    swiWaitForVBlank();
    if (REG_DISPCAPCNT & DCAP_ENABLE) {
        REG_DISPCAPCNT = 0;
        vramSetBankA(VRAM_A_MAIN_BG);
        return 0;
    }
    REG_DISPCNT = (REG_DISPCNT & ~DISPLAY_MODE_MASK) | MODE_VRAM_A;
    holdingFrame = true;
    if (!loadRoom(NULL, current, true, stream.read, stream.buffer)) {
        releaseFrame();
        return -1;
    }
    sectorIndexActivate(&stream.index, stream.pending);
    return 1;
}

bool roomLoadShared(FILE *file)
{
    return loadRoom(file, MusicRoom, false, 0, NULL);
}

static bool updateRoomFrustum(ClipPlane planes[6], int scale)
{
    int clip[16];
    glGetFixed(GL_GET_MATRIX_CLIP, clip);
    if (visibilityValid && !memcmp(clip, visibilityMatrix, sizeof clip)) return false;
    memcpy(visibilityMatrix, clip, sizeof clip);
    visibilityValid = true;
    for (unsigned axis = 0; axis < 3; axis++) {
        ClipPlane *low = &planes[2*axis], *high = low+1;
        for (unsigned i = 0; i < 3; i++) {
            low->normal[i] = scale*(clip[4*i+3]+clip[4*i+axis]);
            high->normal[i] = scale*(clip[4*i+3]-clip[4*i+axis]);
            low->corner[i] = i + (low->normal[i] < 0 ? 0 : 3);
            high->corner[i] = i + (high->normal[i] < 0 ? 0 : 3);
        }
        low->offset = ((int64_t)clip[15]+clip[12+axis])*4096;
        high->offset = ((int64_t)clip[15]-clip[12+axis])*4096;
    }
    return true;
}

static ARM_CODE inline bool chunkVisible(const GeometryChunk *chunk, const ClipPlane planes[6])
{
    const int16_t *bounds = chunk->bounds;
    for (unsigned i = 0; i < 6; i++) {
        const ClipPlane *p = &planes[i];
        int64_t distance = p->offset
                         + (int64_t)p->normal[0]*bounds[p->corner[0]]
                         + (int64_t)p->normal[1]*bounds[p->corner[1]]
                         + (int64_t)p->normal[2]*bounds[p->corner[2]];
        // Leave room for the geometry engine's fixed-point rounding.
        if (distance < -8*4096) return false;
    }
    return true;
}

static inline void submitGeometry(const uint32_t *commands, unsigned words)
{
    // Commands are flushed at load. Finish the DMA before the next GPU write.
    while (dmaBusy(0)) {}
    dmaSetParams(0, commands, (void *)&GFX_FIFO, DMA_FIFO | words);
    while (dmaBusy(0)) {}
}

// Vertices share shaded positions and normals, with independent texture coordinates.
static ARM_CODE void submitLitGeometry(const LitCorner *corners, unsigned count)
{
    static uint32_t commands[5*4*ChunkQuads] __attribute__((aligned(32)));
    uint32_t *out = commands;
    for (unsigned i = 0; i < count; i++) {
        const LitCorner *corner = &corners[i];
        const LitPoint *point = &lightPoints[corner->point];
        *out++ = FIFO_COMMAND_PACK(FIFO_COLOR, FIFO_TEX_COORD, FIFO_VERTEX16, 0);
        *out++ = lightColors[corner->point];
        *out++ = ((uint32_t)corner->v << 20) | ((uint32_t)corner->u << 4);
        *out++ = (uint16_t)point->x | ((uint32_t)(uint16_t)point->y << 16);
        *out++ = (uint32_t)(int32_t)point->z;
    }
    unsigned words = out-commands;
    DC_FlushRange(commands, words*sizeof(*commands));
    submitGeometry(commands, words);
}

static ARM_CODE void submitVisible(const uint32_t *commands, const GeometryChunk *chunk,
                                   unsigned count, bool *inView, const ClipPlane *updated)
{
    unsigned run = 0;
    for (unsigned i = 0; i < count; i++) {
        if (updated) inView[i] = chunkVisible(&chunk[i], updated);
        if (inView[i]) {
            run += chunk[i].words;
        } else {
            if (run) submitGeometry(commands, run);
            commands += run + chunk[i].words;
            run = 0;
        }
    }
    if (run) submitGeometry(commands, run);
}

static const PropGlow *prepareParts(const Medallion *medal, int scale, const Flashlight *lamp)
{
    const PropGlow *glow = NULL;
    unsigned shift = scale == 4 ? 1 : scale == 2 ? 2 : 3;
    for (unsigned state = 0; state < RoomPartCount; state++) {
        RoomPart *part = &parts[state];
        if (!part->present) continue;
        part->visible = roomPropPose(state, medal, currentOrigin, scale, &part->pose);
        if (!part->visible || !part->count) continue;
        if (part->emissive) {
            if (!glow) glow = roomPropGlow(state);
        } else if (state == StaticBatch)
            lightingShade(lightPoints, lightColors, part->count, lamp, shift);
        else
            lightingShadeProp(lightPoints+part->first, lightColors+part->first, part->count,
                              lamp, shift, &part->pose, part->itemPalette);
    }
    return glow;
}

static bool pushPose(const PropPose *pose)
{
    const int *p = pose->pivot, *d = pose->shift;
    if (!(pose->angle | pose->pitch | pose->yaw | d[0] | d[1] | d[2])) return false;
    glPushMatrix();
    glTranslatef32(p[0]+d[0], p[1]+d[1], p[2]+d[2]);
    if (pose->yaw) glRotateYi(pose->yaw);
    if (pose->pitch) glRotateXi(pose->pitch);
    if (pose->angle) {
        if (pose->axis == PropX) glRotateXi(pose->angle);
        else if (pose->axis == PropY) glRotateYi(pose->angle);
        else glRotateZi(pose->angle);
    }
    glTranslatef32(-p[0], -p[1], -p[2]);
    return true;
}

// Match the six LM ordering buckets without translating decals off
// their backing surfaces. Uniform eye-space scaling changes W (depth)
// while leaving X/W and Y/W unchanged. The projection stack has one slot.
static void changeDepthLayer(unsigned previous, unsigned next)
{
    glMatrixMode(GL_PROJECTION);
    if (previous) glPopMatrix(1);
    if (next) {
        int scale = 4096 + 32*layerRank[next];
        glPushMatrix();
        glScalef32(scale, scale, scale);
    }
    glMatrixMode(GL_MODELVIEW);
}

// Hardware fog can round all three channels on the same scanline.
// Perturb the low bit before fogging. The translucent pass keeps the
// opaque W depth and fog flag, so it follows every surface in the view.
static void ditherFog(int horizontal, int vertical, int near)
{
    glLoadIdentity();
    GFX_TEX_FORMAT = ((EnemyTextureOffset+EffectTextureOffset)>>3) | GL_TEXTURE_WRAP_S |
                     GL_TEXTURE_WRAP_T | GL_TEXTURE_COLOR0_TRANSPARENT | (GL_RGB16<<26);
    GFX_PAL_FORMAT = 2*EffectFirstPalette;
    glPolyFmt(POLY_ALPHA(1) | POLY_FOG | POLY_ID(63) | POLY_CULL_NONE);
    glColor(RGB15(31,31,31));
    int x = horizontal*2, y = vertical*2, z = -near*2;
    glBegin(GL_QUADS);
    glTexCoord2t16(0,0);             glVertex3v16(-x,y,z);
    glTexCoord2t16(256*16,0);        glVertex3v16(x,y,z);
    glTexCoord2t16(256*16,192*16);   glVertex3v16(x,-y,z);
    glTexCoord2t16(0,192*16);        glVertex3v16(-x,-y,z);
    glEnd();
}

void roomDraw(const Medallion *medal)
{
    bool solved = medal->phase >= MedalLanded;
    bool gameplay = playerReady() && (medal->phase == MedalHanging || medal->phase == MedalFinished);
    bool slot = slotActive(), phone = phoneActive();
    bool stall = shotgunStallActive();
    bool arena = current == SplitHeadArena;
    bool street = roomStorage(current) != RoomFlat;
    bool descent = arenaLiftActive(), arenaIntro = arena && arenaIntroActive();
    bool schoolEvent = churchBellActive();
    bool dahlia = dahliaActive();
    // Open the PS1 framing vertically without changing the camera's focal length.
    glViewport(0, 0, 255, 191);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    const int distance = cinematicBorderZoom() ? cameraEventProjection(cinematicBorderShade()) :
                         cinematicOwnsCamera() ? cinematicProjection() : phone ? phoneProjection() :
                         descent ? arenaLiftProjection() :
                         statueCamera() || slot || stall || arenaIntro || schoolEvent || roofValveCloseCamera() ? 376 :
                         arena ? playerCameraEventProjection() : gameplay ? playerMapProjection() :
                         medal->phase == MedalHanging ? 353 : medal->projection;
    const int near = playerDoorCameraActive() ? 512 : 1024; // Q12 scene units.
    int horizontal = 160 * near / distance;
    int vertical = 120 * near / distance;
    glFrustumf32(-horizontal, horizontal, -vertical, vertical, near, inttof32(street ? 9 : 16));
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    // Medallion scene cameras in the renderer's Q12 coordinates.
    int eyeY = solved ? 5345 : 4853;
    if (gameplay) {
        eyeY = playerSetCamera();
    } else if (solved)
        gluLookAtf32(-2846, eyeY, -4362, 3276, 286, -6348, 0, 4096, 0);
    else
        gluLookAtf32(5529, eyeY, -4034, -757, 4505, -9277, 0, 4096, 0);

    // vbSetWorldScreenMatrix applies the PS1 224/240 vertical correction
    // to camera-relative world coordinates before rotating them.
    glTranslatef32(0, eyeY, 0);
    glScalef32(inttof32(1), 4096*224/240, inttof32(1));
    glTranslatef32(0, -eyeY, 0);

    glEnable(GL_TEXTURE_2D | GL_BLEND);
    unsigned fog = lightingPrepare(arena ? arenaLight() : -1, dahlia, playerRoadLight());
    glClearPolyID(63);
    glClearDepth(0x7fff);
    uint16_t color = lightingAmbientColor();
    glColor(color);
    Flashlight lamp = {0};
    CombatBeam beam = {0};
    PropGlow held = {0};
    bool showLamp = false;
    const LitCorner *lit = litGeometry;
    const uint32_t *commands = geometry;
    const GeometryChunk *chunk = chunks;
    bool *inView = visibleChunks;
    ClipPlane planes[6];
    // Only the room geometry gets the additional scale, applied below.
    int geometryScale = street ? 4 : wideGeometry ? 2 : 1;
    const ClipPlane *updated = updateRoomFrustum(planes, geometryScale) ? planes : NULL;
    if (playerReady() && !roofValveHidePlayer()) {
        GFX_TEX_FORMAT = (skin.offset >> 3) | (TEXTURE_SIZE_256 << 20)
                         | (TEXTURE_SIZE_256 << 23) | (GL_RGB16 << 26);
        unsigned receiverTexture = 0, receiverPalette = 0;
        if (phoneHolding()) {
            const Page *receiver = &pages[header.pages-1];
            receiverTexture = (receiver->offset >> 3) | (TEXTURE_SIZE_64 << 20) |
                              (TEXTURE_SIZE_64 << 23) | (GL_RGB16 << 26);
            receiverPalette = receiver->firstPalette;
        }
        showLamp = playerDraw(skin.firstPalette, fog, lit ? &lamp : NULL, &beam, &held, receiverTexture,
                              receiverPalette, !lockerBodyActive() && !stall && !cinematicHidesPlayer());
    }
    if (arena) splitHeadDraw();
    enemyDraw(fog, &lamp);
    cherylDraw(fog, color);
    cafeDraw(fog, color);
    cafeWindowDraw(fog, color);
    if (dahlia) dahliaDraw(fog, color);
    if (lit && roofValveHidePlayer()) {
        CameraPose camera;
        roofValveView(&camera);
        int dx = (camera.watchX-camera.x)/16, dy = (camera.watchY-camera.y)/16,
            dz = (camera.watchZ-camera.z)/16;
        int length = sqrt32(dx*dx+dy*dy+dz*dz);
        if (length) {
            RoomOrigin origin = roomOrigin();
            lamp = (Flashlight){.x=(camera.x-origin.x)/16, .y=(camera.y > -6144 ? camera.y : -6144)/16,
                .z=(camera.z-origin.z)/16, .dx=4096*dx/length, .dy=4096*dy/length, .dz=4096*dz/length};
        }
    }
    const PropGlow *glow = prepareParts(medal, geometryScale, &lamp);
    if (held.radius) glow = &held;
    if (roofWater && roofValveHidePlayer()) {
        const Page *water = &pages[header.pages-1];
        roofValveDrawWater((water->offset >> 3) | (TEXTURE_SIZE_128 << 20) | (TEXTURE_SIZE_128 << 23) |
                          (GL_RGB16 << 26) | GL_TEXTURE_COLOR0_TRANSPARENT, 2*water->firstPalette, fog);
    }
    if (courtyardGutter && (roofDrainFlags() & RoofKeyFlushed)) {
        const Page *water = &pages[header.pages-1];
        otherworldDrawDrainWater((water->offset >> 3) | (TEXTURE_SIZE_64 << 20) | (TEXTURE_SIZE_128 << 23) |
                            (GL_RGB16 << 26) | GL_TEXTURE_COLOR0_TRANSPARENT, 2*water->firstPalette, fog, gutterFrame);
    }
    if (geometryScale != 1) {
        glPushMatrix();
        glScalef32(inttof32(geometryScale), inttof32(geometryScale), inttof32(geometryScale));
    }
    unsigned depthLayer = 0;
    const RoomPart *boundPart = NULL;
    bool pushed = false;
    for (unsigned i = 0; i < header.batches; i++) {
        const Batch *b = &batches[i];
        unsigned count = batchWords[i];
        unsigned block = lit ? ChunkQuads : StreetChunkQuads;
        unsigned chunkCount = (b->quads+block-1)/block;
        const RoomPart *part = &parts[b->state];
        if (count && part->visible) {
            unsigned layer = b->flags >> BatchLayerShift;
            if (layer != depthLayer) {
                changeDepthLayer(depthLayer, layer);
                depthLayer = layer;
            }
            if (part != boundPart) {
                if (pushed) glPopMatrix(1);
                pushed = pushPose(&part->pose);
                boundPart = part;
            }
            const Page *p = &pages[b->page];
            unsigned width = p->width == 64 ? TEXTURE_SIZE_64 :
                             p->width == 128 ? TEXTURE_SIZE_128 : TEXTURE_SIZE_256;
            GFX_TEX_FORMAT = (b->flags & 4) ? 0 :
                             (p->offset >> 3) | (width << 20) | (TEXTURE_SIZE_256 << 23)
                             | (GL_RGB16 << 26) | ((b->flags & 2) ? GL_TEXTURE_COLOR0_TRANSPARENT : 0);
            GFX_PAL_FORMAT = (p->firstPalette + b->palette) * 2;
            // PS1 visible faces wind clockwise in these screen coordinates.
            // Reduced coverage with the expanded palette approximates the
            // additive FT4 pass. Its fixed modulation is independent of fog.
            unsigned alpha = (b->flags & 1) ? (part->emissive ? 10 : 16) : 31;
            glPolyFmt(POLY_ALPHA(alpha) | POLY_CULL_FRONT | (part->emissive ? 0 : fog));
            glBegin(GL_QUADS);
            if (lit) {
                const LitCorner *vertices = lit;
                for (unsigned j = 0; j < chunkCount; j++) {
                    if (updated) inView[j] = chunkVisible(&chunk[j], updated);
                    if (b->state != StaticBatch || inView[j]) submitLitGeometry(vertices, chunk[j].words);
                    vertices += chunk[j].words;
                }
            } else if (b->state == StaticBatch)
                submitVisible(commands, chunk, chunkCount, inView, updated);
            else
                submitGeometry(commands, count);
            glEnd();
        }
        if (lit) lit += count;
        else commands += count;
        chunk += chunkCount;
        inView += chunkCount;
    }
    if (depthLayer) changeDepthLayer(depthLayer, 0);
    if (pushed) glPopMatrix(1);
    if (arena) {
        const Page *fire = &pages[3];
        arenaDrawFire((fire->offset >> 3) | (TEXTURE_SIZE_128 << 20) | (TEXTURE_SIZE_128 << 23) |
                      (GL_RGB16 << 26) | GL_TEXTURE_COLOR0_TRANSPARENT, fire->firstPalette);
    }
    if (current == OtherworldLockerRoom) lockerBodyDraw(fog, &lamp);
    statueDrawSmoke();
    if (geometryScale != 1) glPopMatrix(1);
    particlesDraw(visibilityMatrix, horizontal, vertical, near, distance,
                  showLamp && lit ? &lamp : NULL, glow, beam.color ? &beam : NULL);
    if (fog && !lightingDark() && !lightingInterior()) ditherFog(horizontal, vertical, near);
    pickupDrawItem();
    glFlush(GL_WBUFFERING);
    if (holdingFrame) releaseFrame();
}
