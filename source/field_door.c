#include <nds.h>
#include "field_door.h"
#include "cinematic.h"
#include "town_note.h"
#include "arena.h"
#include "field_audio.h"
#include "opening.h"
#include "pickup.h"
#include "map_discovery.h"

typedef enum { Library, Classroom, Gordon, BankCount } NoticeBank;

static bool notice(FieldEventAsset open, NoticeBank bank, DoorMessage message, unsigned flag,
                   FieldInteraction *response)
{
    static const char *names[BankCount] = {"librarylock", "eastdoor", "gordondoor"};
    static bool loaded[BankCount];
    if (!loaded[bank]) {
        FILE *file = open(names[bank]);
        if (file) {
            bool ok = bank == Gordon ? gordonDoorLoad(file) : schoolDoorLoad(file, bank == Classroom);
            loaded[bank] = ok && fgetc(file) == EOF && !ferror(file);
            fclose(file);
        }
        if (!loaded[bank]) {
            response->error = "Missing or invalid door notice.\nRun the asset converter.";
            return false;
        }
    }
    return schoolDoorStart(message, flag);
}

typedef struct {
    int32_t x, z;
    uint8_t axis, width;
    uint16_t mark;
} DoorEdge;
_Static_assert(sizeof(DoorEdge) == 12, "door notice layout");

static const MapOverlay overlays[] = {
    MapSchoolGround, MapSchoolUpper, MapOtherworldGround, MapOtherworldUpper, MapSchoolRestored
};
typedef struct {
    uint16_t jammed, locked;
    DoorEdge edges[24];
} DoorNotices;
static DoorNotices notices[sizeof overlays/sizeof *overlays];

bool fieldDoorLoadNotices(FILE *file)
{
    char magic[4];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHJ3", 4)) return false;
    for (unsigned i = 0; i < sizeof notices/sizeof *notices; i++) {
        DoorNotices *bank = &notices[i];
        if (fread(&bank->jammed, sizeof bank->jammed, 1, file) != 1 ||
            fread(&bank->locked, sizeof bank->locked, 1, file) != 1) return false;
        unsigned count = bank->jammed + bank->locked;
        if (count > sizeof bank->edges/sizeof *bank->edges ||
            fread(bank->edges, sizeof *bank->edges, count, file) != count) return false;
        for (unsigned j = 0; j < count; j++) {
            const DoorEdge *edge = &bank->edges[j];
            if (!roomPointValid(edge->x, edge->z) || edge->axis > 3 || !edge->width || !mapMarkValid(edge->mark)) return false;
        }
    }
    return jammedDoorMessageLoad(file) && fgetc(file) == EOF && !ferror(file);
}

// Run only after the route's own travel, key and latch checks. Some
// locked edges have a message and a mark but no playable destination.
bool fieldDoorInspect(FieldEventAsset open, GameState *state, FieldInteraction *response)
{
    MapOverlay map = roomOverlay(roomCurrent());
    for (unsigned i = 0; i < sizeof notices/sizeof *notices; i++) {
        if (overlays[i] != map) continue;
        const DoorNotices *bank = &notices[i];
        for (unsigned j = 0; j < bank->jammed + bank->locked; j++) {
            const DoorEdge *edge = &bank->edges[j];
            if (!playerFacingMapEdge(edge->x, edge->z, 64*edge->axis, edge->width)) continue;
            bool jammed = j < bank->jammed;
            if (jammed ? schoolDoorStart(DoorJammedMessage, 0) :
                         notice(open, Classroom, DoorLockedMessage, 0, response)) {
                gameSetEvent(state, edge->mark, true);
                fieldAudioPlay(jammed ? DoorJammed : DoorLocked);
            }
            return true;
        }
        break;
    }
    return false;
}

static bool keyNotice(FieldEventAsset open, const DoorLock *lock, FieldInteraction *response)
{
    static const struct { ItemId key; NoticeBank bank; DoorMessage message; } keys[] = {
        {ItemLibraryReserveKey, Library, LibraryKeyMessage},
        {ItemClassroomKey, Classroom, ClassroomKeyMessage},
        {ItemGordonKey, Gordon, GordonKeyMessage},
    };
    for (unsigned i = 0; i < sizeof keys/sizeof keys[0]; i++) {
        if (lock->key != keys[i].key) continue;
        unsigned flag = lock->kind == DoorLockReserve ? 0 : lock->flag;
        if (!notice(open, keys[i].bank, keys[i].message, flag, response)) return false;
        fieldAudioPlay(UseKeySound);
        return true;
    }
    return false;
}

bool fieldDoorUseKey(FieldEventAsset open, ItemId key, FieldInteraction *response)
{
    const Door *door = playerDestination(true).source;
    return door && door->lock.key == key && !roomDoorUnlocked(&door->lock) &&
           keyNotice(open, &door->lock, response);
}

bool fieldDoorBlocks(FieldEventAsset open, RoomExit exit, GameState *state, FieldInteraction *response)
{
    const Door *door = exit.source;
    if (!door) return false;
    if (exit.room == OpeningStreet) {
        response->changed = response->resetClock = openingGateReminder(open);
        if (!response->changed) response->error = "Missing or invalid chase dialogue.";
        return true;
    }
    const DoorLock *lock = &door->lock;
    if ((lock->options & DoorClosesAfterGordon) && (schoolDoorFlags() & GordonDoorUnlocked)) {
        notice(open, Gordon, SchoolFinishedMessage, 0, response);
        return true;
    }
    // For ordinary one-way latches the PS1 travel prerequisite is the
    // same event bit that draws the open arrows on the map.
    if (lock->options & DoorEventLatch) {
        unsigned opened = roomDoorMark(door, exit.arrival, false);
        if (opened && gameEvent(state, opened)) return false;
        bool release = lock->options & DoorUnlatchFromHere;
        unsigned mark = release ? opened : roomDoorMark(door, exit.arrival, true);
        if (notice(open, Classroom, release ? DoorUnlatchedMessage : DoorLockedMessage, 0, response)) {
            if (mark) gameSetEvent(state, mark, true);
            fieldAudioPlay(release ? DoorUnlock : DoorLocked);
        }
        return true;
    }
    bool unlocked = roomDoorUnlocked(lock);
    bool unlatch = lock->options & DoorUnlatchFromHere;
    bool hasKey = lock->key != ItemNone && inventoryAmount(lock->key);
    unsigned mark = roomDoorMark(door, exit.arrival, !unlocked && !unlatch && !hasKey);
    if (mark) gameSetEvent(state, mark, true);
    if (unlocked) return false;
    if (unlatch && (lock->options & DoorOriginalLatch) && !arenaCleared()) {
        if (latchStart()) fieldAudioPlay(DoorUnlock);
    } else if (lock->kind == DoorLockWestHall) {
        if (westLatchStart(unlatch)) fieldAudioPlay(unlatch ? DoorUnlock : DoorLocked);
    } else if (hasKey) {
        keyNotice(open, lock, response);
    } else if (!(lock->options & DoorSilentWhenLocked) || !arenaCleared()) {
        NoticeBank bank = lock->kind == DoorLockReserve ? Library : Classroom;
        DoorMessage message = unlatch ? DoorUnlatchedMessage : DoorLockedMessage;
        if (notice(open, bank, message, unlatch ? lock->flag : 0, response))
            fieldAudioPlay(unlatch ? DoorUnlock : DoorLocked);
    }
    return true;
}

// MAP2_S00 events 64/65 and 68. The USA trace starts the sound and
// spends the key before message 31. Only a later action opens the door.
static bool levinDoorMessage(void)
{
    return cinematicAge() >= 15 && cinematicPrompt(gameEvent(&activeGame, LevinDoorOpen) ? 1 : 0);
}

bool fieldDoorLevin(FieldEventAsset open)
{
    static const Cinematic scene = {
        .asset = "levindoor", .count = 2, .complete = levinDoorMessage, .buttons = KEY_A | KEY_B
    };
    if (!cinematicStart(&scene, open)) return false;
    if (gameEvent(&activeGame, HouseKeyTaken) && inventoryRemove(ItemHouseKey, 1)) {
        gameSetEvent(&activeGame, LevinDoorOpen, true);
        gameSetEvent(&activeGame, DoghouseDot, true);
        fieldAudioPlay(UseKeySound);
    } else fieldAudioPlay(DoorLocked);
    playerStopMovement();
    return true;
}
