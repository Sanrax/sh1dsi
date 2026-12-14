#include <assert.h>
#include "field_door.h"
#include "field_audio.h"
#include "pickup.h"
#include "arena.h"

static Door door;
static bool missing, unlocked, keyed, latch;
static DoorMessage message;
static int sound;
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

int main(void)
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
    door.lock.options = DoorOriginalLatch;
    assert(fieldDoorBlocks(asset, exit, &state, &result) && latch && sound == DoorUnlock);
    puts("Verified locked, keyed, latched, traversable and closed routes and missing notice retry.");
}
