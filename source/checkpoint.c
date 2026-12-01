#include "checkpoint.h"
#include "room.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char magic[4];
    uint32_t generation;
    int32_t x, z;
    uint32_t ticks, saves;
    uint16_t yaw;
    uint8_t room, eventFlags;
    uint16_t flags, schoolFlags;
    uint32_t ammo, checksum;
} Record;
_Static_assert(sizeof(Record) == 40 && offsetof(Record, flags) == 28 &&
               offsetof(Record, ammo) == 32, "checkpoint layout");

static uint32_t checksum(const Record *r, size_t length)
{
    const uint8_t *data = (const uint8_t *)r;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < length; i++)
        hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

static unsigned shellSupply(unsigned flags)
{
    return ShotgunCapacity*(!!(flags & BasementShellsTaken)+!!(flags & BasementSpareShellsTaken));
}

static Checkpoint decode(const Record *r)
{
    char version = r->magic[3];
    unsigned flags = version == '1' ? r->eventFlags : r->flags;
    unsigned school = version >= '3' ? r->schoolFlags : 0;
    if (version >= '9') school |= (r->ammo >> 19) << 16;
    return (Checkpoint){.x = r->x, .z = r->z, .ticks = r->ticks, .saves = r->saves,
                        .yaw = r->yaw, .room = r->room, .flags = flags, .schoolFlags = school,
                        .lockerFlags = version >= '4' ? r->eventFlags : 0,
                        .shotgunLoaded = version >= '5' ? r->ammo & 255 : (school & ShotgunTaken ? ShotgunCapacity : 0),
                        .shotgunReserve = version >= '5' ? (r->ammo >> 8) & 255 : shellSupply(school),
                        .splitHeadCleared = version >= '6' && (r->ammo & (1u << 16)),
                        .gordonKeyTaken = version >= '7' && (r->ammo & (1u << 17)),
                        .churchMarked = version >= '8' && (r->ammo & (1u << 18))};
}

static bool valid(const Checkpoint *p)
{
    unsigned initialAmmo = p->schoolFlags & ShotgunTaken ? ShotgunCapacity : 0;
    bool atInfirmary = p->room == Infirmary &&
                       p->x >= 52*4096 && p->x <= 66*4096 &&
                       p->z >= 133*4096 && p->z <= 147*4096;
    bool atGordon = p->room == GordonHouse && p->splitHeadCleared &&
                    p->x >= 114*4096 && p->x <= 117*4096 &&
                    p->z >= 297*4096 && p->z <= 300*4096;
    bool atChurch = p->room == BalkanChurch && (p->schoolFlags & ChurchFilmSeen) &&
                    p->x >= 17*4096 && p->x <= 20*4096 &&
                    p->z >= 13*4096 && p->z <= 15*4096;
    bool atBridge = p->room == BridgeControl && p->splitHeadCleared &&
                    p->x >= -46*4096 && p->x <= -42*4096 &&
                    p->z >= 345*4096 && p->z <= 347*4096;
    return (atInfirmary || atGordon || atChurch || atBridge) && p->yaw < 4096 && p->saves &&
           !(p->flags & ~(PianoSolved | PickupFlags | LatchOpen | NotebookRead | HandOpened | TowerFlags | BoilerPowered)) &&
           (!(p->flags & SilverHeld) || (p->flags & PianoSolved)) &&
           (!(p->flags & HandOpened) || (p->flags & ChemicalTaken)) &&
           (!(p->flags & GoldHeld) || (p->flags & HandOpened)) &&
           (!(p->flags & SunPlaced) || (p->flags & GoldHeld)) &&
           (!(p->flags & MoonPlaced) || (p->flags & SilverHeld)) &&
           (!(p->flags & BoilerPowered) || (p->flags & MoonPlaced)) &&
           (!(p->gordonKeyTaken || p->churchMarked) || p->splitHeadCleared) &&
           !(p->schoolFlags & ~(UINT16_MAX | RestoredSchoolFlags)) &&
           (!(p->schoolFlags & RestoredSchoolFlags) || p->splitHeadCleared) &&
           (!(p->schoolFlags & (GordonAddressMarked | GordonDoorUnlocked)) || p->gordonKeyTaken) &&
           (!(p->schoolFlags & DahliaSeen) || (p->schoolFlags & ChurchFilmSeen)) &&
           (!(p->schoolFlags & (FlaurosTaken | DrawbridgeKeyTaken)) || (p->schoolFlags & DahliaSeen)) &&
           (!(p->schoolFlags & DrawbridgePowered) || (p->schoolFlags & DrawbridgeKeyTaken)) &&
           (!(p->schoolFlags & DrawbridgeLowered) || (p->schoolFlags & DrawbridgePowered)) &&
           !(p->lockerFlags & ~LockerFlags) &&
           p->shotgunLoaded <= initialAmmo && p->shotgunReserve <= shellSupply(p->schoolFlags) &&
           (!(p->schoolFlags & ShotgunTaken) || (p->schoolFlags & ShotgunStallOpen)) &&
           (!(p->lockerFlags & LockerBodyFell) || (p->lockerFlags & CatLockerOpened)) &&
           (!(p->lockerFlags & LibraryReserveKeyTaken) || (p->lockerFlags & LockerBodyFell)) &&
           (!(p->lockerFlags & LibraryReserveUnlocked) || (p->lockerFlags & LibraryReserveKeyTaken)) &&
           (!(p->schoolFlags & RoofBallPlugged) || (p->flags & RubberBallHeld)) &&
           (!(p->schoolFlags & ClassroomDoorUnlocked) || (p->schoolFlags & ClassroomKeyTaken)) &&
           (!(p->schoolFlags & (RoofKeyFlushed | ClassroomKeyTaken)) ||
            (p->schoolFlags & RoofPuzzleFlags) == RoofPuzzleFlags);
}

static bool validRecord(const Record *r, size_t size)
{
    if (size < offsetof(Record, ammo) || memcmp(r->magic, "SHC", 3)) return false;
    char version = r->magic[3];
    if (version == '1' && size == offsetof(Record, ammo)) {
        // SHC1 stored an 8-bit flag byte and its checksum at offset 28.
        uint32_t oldChecksum;
        memcpy(&oldChecksum, (const uint8_t *)r+offsetof(Record, flags), sizeof oldChecksum);
        if ((r->eventFlags & HandOpened) || oldChecksum != checksum(r, offsetof(Record, flags)))
            return false;
    } else if (version >= '2' && version <= '4' && size == offsetof(Record, checksum)) {
        if ((version == '2' && r->schoolFlags) || (version < '4' && r->eventFlags) ||
            r->ammo != checksum(r, offsetof(Record, ammo)))
            return false;
    } else if (version < '5' || (version > '9' && (version < 'A' || version > 'D')) || size != sizeof *r ||
               r->ammo >> (version >= 'C' ? 29+2*(version-'C') : version >= 'A' ? 25+version-'A' : version == '9' ? 24 : 16+version-'5') ||
               r->checksum != checksum(r, offsetof(Record, checksum))) {
        return false;
    }
    Checkpoint point = decode(r);
    return valid(&point);
}

static FILE *openCopy(const char *dir, unsigned slot, unsigned copy, const char *mode)
{
    char path[64];
    int length = snprintf(path, sizeof path, "%s/diag%02u%c.sav", dir, slot+1, 'a'+copy);
    if (slot >= SaveSlots || length < 0 || (size_t)length >= sizeof path) {
        errno = EINVAL;
        return NULL;
    }
    return fopen(path, mode);
}

static SlotState readCopy(const char *dir, unsigned slot, unsigned copy, Record *r)
{
    FILE *file = openCopy(dir, slot, copy, "rb");
    if (!file) return errno == ENOENT ? SlotEmpty : SlotUnavailable;
    r->checksum = 0;
    size_t size = fread(r, 1, sizeof *r, file);
    bool ok = fgetc(file) == EOF && validRecord(r, size);
    bool failed = ferror(file);
    if (fclose(file) || failed) return SlotUnavailable;
    return ok ? SlotReady : SlotDamaged;
}

// Keep the last verified generation intact until its replacement has closed
// and can be read back from the volume.
static SlotState latest(const char *dir, unsigned slot, Record *out, unsigned *copy)
{
    Record other;
    SlotState a = readCopy(dir, slot, 0, out), b = readCopy(dir, slot, 1, &other);
    if (a == SlotUnavailable || b == SlotUnavailable) return SlotUnavailable;
    if (b == SlotReady && (a != SlotReady || (int32_t)(other.generation-out->generation) > 0)) {
        *out = other;
        *copy = 1;
        return SlotReady;
    }
    *copy = a == SlotEmpty && b == SlotDamaged ? 1 : 0;
    if (a == SlotReady) return SlotReady;
    return a == SlotEmpty && b == SlotEmpty ? SlotEmpty : SlotDamaged;
}

SlotState checkpointRead(const char *dir, unsigned slot, Checkpoint *out)
{
    Record r;
    unsigned copy;
    SlotState state = latest(dir, slot, &r, &copy);
    if (state == SlotReady) *out = decode(&r);
    return state;
}

bool checkpointWrite(const char *dir, unsigned slot, const Checkpoint *point)
{
    Record old;
    unsigned copy;
    SlotState state = latest(dir, slot, &old, &copy);
    if (state == SlotUnavailable) return false;
    if (!valid(point)) return false;
    Record r = {.magic = {'S','H','C','D'},
                .generation = state == SlotReady ? old.generation+1 : 1,
                .x = point->x, .z = point->z, .ticks = point->ticks, .saves = point->saves,
                .yaw = point->yaw, .room = point->room, .eventFlags = point->lockerFlags,
                .flags = point->flags, .schoolFlags = (uint16_t)point->schoolFlags,
                .ammo = point->shotgunLoaded | ((uint32_t)point->shotgunReserve << 8) |
                        ((uint32_t)point->splitHeadCleared << 16) | ((uint32_t)point->gordonKeyTaken << 17) |
                        ((uint32_t)point->churchMarked << 18) | ((point->schoolFlags >> 16) << 19)};
    r.checksum = checksum(&r, offsetof(Record, checksum));
    unsigned target = state == SlotEmpty ? 0 : 1-copy;
    FILE *file = openCopy(dir, slot, target, "wb");
    if (!file) return false;
    bool written = fwrite(&r, 1, sizeof r, file) == sizeof r;
    if (fclose(file) || !written) return false;
    return readCopy(dir, slot, target, &old) == SlotReady && !memcmp(&old, &r, sizeof r);
}
