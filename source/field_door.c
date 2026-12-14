#include "field_door.h"
#include "arena.h"
#include "field_audio.h"
#include "pickup.h"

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
    const DoorLock *lock = &door->lock;
    if ((lock->options & DoorClosesAfterGordon) && (schoolDoorFlags() & GordonDoorUnlocked)) {
        notice(open, Gordon, SchoolFinishedMessage, 0, response);
        return true;
    }
    bool unlocked = roomDoorUnlocked(lock);
    bool unlatch = lock->options & DoorUnlatchFromHere;
    bool hasKey = lock->key != ItemNone && inventoryAmount(lock->key);
    unsigned mark = roomDoorMark(door, exit.arrival, !unlocked && !unlatch && !hasKey);
    if (mark) gameSetEvent(state, mark, true);
    if (unlocked) return false;
    if ((lock->options & DoorOriginalLatch) && !arenaCleared()) {
        if (latchStart()) fieldAudioPlay(DoorUnlock);
    } else if (lock->kind == DoorLockWestHall) {
        if (westLatchStart(unlatch)) fieldAudioPlay(unlatch ? DoorUnlock : DoorLocked);
    } else if (hasKey) {
        keyNotice(open, lock, response);
    } else if (!(lock->options & DoorSilentWhenLocked)) {
        NoticeBank bank = lock->kind == DoorLockReserve ? Library : Classroom;
        DoorMessage message = unlatch ? DoorUnlatchedMessage : DoorLockedMessage;
        if (notice(open, bank, message, unlatch ? lock->flag : 0, response))
            fieldAudioPlay(unlatch ? DoorUnlock : DoorLocked);
    }
    return true;
}
