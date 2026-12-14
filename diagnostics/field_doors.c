#include <assert.h>
#include "field_door.h"
#include "field_audio.h"
#include "pickup.h"
#include "arena.h"

static Door door;
static bool missing, unlocked, keyed, latch;
static DoorMessage message;
static int sound;
static MapOverlay map;
static int edgeX, edgeZ;
static unsigned axis, width;

RoomId roomCurrent(void) { return MusicRoom; }
MapOverlay roomOverlay(RoomId room) { assert(room == MusicRoom); return map; }
bool playerFacingMapEdge(int x, int z, unsigned heading, unsigned size)
{
    return x == edgeX && z == edgeZ && heading == axis && size == width;
}
bool jammedDoorMessageLoad(FILE *file)
{
    return fgetc(file) != EOF && !fseek(file, 0, SEEK_END);
}

static unsigned event, flags;

static FILE *asset(const char *name)
{
    assert(*name);
    return missing ? NULL : tmpfile();
}

bool gordonDoorLoad(FILE *file) { return file != NULL; }
bool schoolDoorLoad(FILE *file, bool classroom) { (void)classroom; return file != NULL; }
bool schoolDoorStart(DoorMessage which, unsigned flag) { message = which; event = flag; return true; }
void fieldAudioPlay(int tone) { sound = tone; }
RoomExit playerDestination(bool action) { assert(action); return (RoomExit){.source = &door}; }
bool roomDoorUnlocked(const DoorLock *lock) { assert(lock == &door.lock); return unlocked; }
unsigned schoolDoorFlags(void) { return flags; }
unsigned inventoryAmount(ItemId key) { assert(key == door.lock.key); return keyed; }
bool arenaCleared(void) { return false; }
bool latchStart(void) { return latch = true; }
bool westLatchStart(bool unlock) { latch = unlock; return true; }
unsigned roomDoorMark(const Door *source, const Door *arrival, bool locked)
{
    assert(source == &door && !arrival);
    return locked ? 19 : 20;
}

static void checkEdges(const char *path)
{
    FILE *file = fopen(path, "rb");
    assert(file && fieldDoorLoadNotices(file));
    static const MapOverlay maps[] = {
        MapSchoolGround, MapSchoolUpper, MapOtherworldGround, MapOtherworldUpper, MapSchoolRestored
    };
    assert(!fseek(file, 4, SEEK_SET));
    unsigned jams = 0, locks = 0;
    for (unsigned i = 0; i < sizeof maps/sizeof *maps; i++) {
        uint16_t counts[2];
        assert(fread(counts, sizeof counts, 1, file) == 1);
        jams += counts[0];
        locks += counts[1];
        for (unsigned j = 0; j < counts[0] + counts[1]; j++) {
            struct { int32_t x, z; uint8_t heading, size; uint16_t mark; } edge;
            assert(fread(&edge, sizeof edge, 1, file) == 1);
            edgeX = edge.x;
            edgeZ = edge.z;
            width = edge.size;
            axis = edge.heading;
            FieldInteraction result = {0};
            GameState state = {0};
            map = MapSchoolBoss;
            assert(!fieldDoorInspect(asset, &state, &result));
            map = maps[i];
            assert(!gameEvent(&state, edge.mark));
            sound = 0;
            assert(fieldDoorInspect(asset, &state, &result) && !result.error);
            assert(gameEvent(&state, edge.mark));
            assert(message == (j < counts[0] ? DoorJammedMessage : DoorLockedMessage));
            assert(sound == (j < counts[0] ? DoorJammed : DoorLocked));
        }
    }
    assert(jams == 36 && locks == 15);
    fclose(file);
}

int main(int argc, char **argv)
{
    FieldInteraction result = {0};
    RoomExit exit = {.source = &door};
    GameState state = {0};
    door.lock = (DoorLock){.key = ItemLibraryReserveKey, .kind = DoorLockReserve, .flag = 31};
    missing = true;
    assert(fieldDoorBlocks(asset, exit, &state, &result) && result.error && !sound);
    result = (FieldInteraction){0};
    missing = false;
    assert(fieldDoorBlocks(asset, exit, &state, &result) && !result.error);
    assert(message == DoorLockedMessage && sound == DoorLocked && gameEvent(&state, 19));
    assert(!gameEvent(&state, 20) && !fieldDoorUseKey(asset, ItemClassroomKey, &result));
    assert(fieldDoorUseKey(asset, ItemLibraryReserveKey, &result));
    assert(message == LibraryKeyMessage && event == 0 && sound == UseKeySound);
    door.lock = (DoorLock){.key = ItemClassroomKey, .flag = 32};
    keyed = true;
    assert(fieldDoorBlocks(asset, exit, &state, &result));
    assert(message == ClassroomKeyMessage && event == 32 && gameEvent(&state, 20));
    unlocked = true;
    assert(!fieldDoorBlocks(asset, exit, &state, &result));
    assert(!fieldDoorUseKey(asset, ItemClassroomKey, &result));
    unlocked = false;
    door.lock = (DoorLock){.key = ItemGordonKey, .flag = GordonDoorUnlocked};
    assert(fieldDoorUseKey(asset, ItemGordonKey, &result) && message == GordonKeyMessage);
    assert(event == GordonDoorUnlocked);
    flags = GordonDoorUnlocked;
    door.lock = (DoorLock){.options = DoorClosesAfterGordon};
    assert(fieldDoorBlocks(asset, exit, &state, &result) && message == SchoolFinishedMessage);
    door.lock = (DoorLock){.kind = DoorLockWestHall};
    assert(fieldDoorBlocks(asset, exit, &state, &result) && !latch && sound == DoorLocked);
    door.lock.options = DoorUnlatchFromHere;
    assert(fieldDoorBlocks(asset, exit, &state, &result) && latch && sound == DoorUnlock);
    latch = false;
    door.lock.options = DoorOriginalLatch | DoorSilentWhenLocked;
    assert(fieldDoorBlocks(asset, exit, &state, &result) && !latch && sound == DoorLocked);
    door.lock.options = DoorOriginalLatch | DoorUnlatchFromHere;
    assert(fieldDoorBlocks(asset, exit, &state, &result) && latch && sound == DoorUnlock);
    gameSetEvent(&state, 20, false);
    door.lock = (DoorLock){.options = DoorEventLatch};
    assert(fieldDoorBlocks(asset, exit, &state, &result) && message == DoorLockedMessage);
    assert(!gameEvent(&state, 20) && gameEvent(&state, 19));
    door.lock.options |= DoorUnlatchFromHere;
    assert(fieldDoorBlocks(asset, exit, &state, &result) && message == DoorUnlatchedMessage);
    assert(gameEvent(&state, 20) && event == 0);
    door.lock.options = DoorEventLatch;
    assert(!fieldDoorBlocks(asset, exit, &state, &result));
    assert(argc == 2);
    checkEdges(argv[1]);
    puts("Verified 36 jammed and 15 locked edges, marks and sounds.");
    puts("Verified locked, keyed, latched, traversable and closed routes and missing notice retry.");
}
