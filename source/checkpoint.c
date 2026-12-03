#include "checkpoint.h"
#include "room.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Save record requires a little-endian host
#endif

// Bump the version whenever semantics or offsets in the on-card state change.
enum { SaveVersion = 4, PreviousSaveVersion = 3 };
typedef struct {
    char magic[4];
    uint16_t version, stateBytes;
    uint32_t generation;
    GameState state;
    uint32_t checksum;
} Record;
_Static_assert(sizeof(GameState) == 328 && sizeof(Record) == 344 &&
               offsetof(Record, state) == 12 && offsetof(Record, checksum) == 340,
               "save record layout");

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

static bool valid(const GameState *p)
{
    unsigned initialAmmo = p->schoolFlags & ShotgunTaken ? ShotgunCapacity : 0;
    unsigned handguns = inventoryStoredAmount(&p->inventory, ItemHandgun);
    bool atInfirmary = p->room == Infirmary &&
                       p->x >= 52*4096 && p->x <= 66*4096 &&
                       p->z >= 133*4096 && p->z <= 147*4096;
    bool atGordon = p->room == GordonHouse && (p->campaignFlags & SplitHeadCleared) &&
                    p->x >= 114*4096 && p->x <= 117*4096 &&
                    p->z >= 297*4096 && p->z <= 300*4096;
    bool atChurch = p->room == BalkanChurch && (p->schoolFlags & ChurchFilmSeen) &&
                    p->x >= 17*4096 && p->x <= 20*4096 &&
                    p->z >= 13*4096 && p->z <= 15*4096;
    bool atBridge = p->room == BridgeControl && (p->campaignFlags & SplitHeadCleared) &&
                    p->x >= -46*4096 && p->x <= -42*4096 &&
                    p->z >= 345*4096 && p->z <= 347*4096;
    return (atInfirmary || atGordon || atChurch || atBridge) && p->yaw < 4096 && p->saves &&
           p->playerHealth > 0 && p->playerHealth <= MaxPlayerHealth &&
           p->healthSaturation >= 0 && p->healthSaturation <= AmpouleDuration &&
           p->difficulty >= DifficultyEasy && p->difficulty <= DifficultyHard &&
           (p->equippedWeapon == ItemNone ||
            (p->equippedWeapon == ItemHandgun && handguns) ||
            (p->equippedWeapon == ItemShotgun && inventoryStoredAmount(&p->inventory, ItemShotgun))) &&
           handguns <= 1 && p->handgunLoaded <= (handguns ? HandgunCapacity : 0) &&
           inventoryValid(&p->inventory) &&
           (!!inventoryStoredAmount(&p->inventory, ItemShotgun) == !!(p->schoolFlags & ShotgunTaken)) &&
           !(p->campaignFlags & ~(SplitHeadCleared | GordonKeyTaken | ChurchMarked)) && !p->reserved &&
           (!gameEvent(p, PictureCardDoorOpened) || (p->flags & PictureCardHeld)) &&
           !(p->flags & ~(PianoSolved | PickupFlags | LatchOpen | NotebookRead | HandOpened | TowerFlags | BoilerPowered)) &&
           (!(p->flags & SilverHeld) || (p->flags & PianoSolved)) &&
           (!(p->flags & HandOpened) || (p->flags & ChemicalTaken)) &&
           (!(p->flags & GoldHeld) || (p->flags & HandOpened)) &&
           (!(p->flags & SunPlaced) || (p->flags & GoldHeld)) &&
           (!(p->flags & MoonPlaced) || (p->flags & SilverHeld)) &&
           (!(p->flags & BoilerPowered) || (p->flags & MoonPlaced)) &&
           (!(p->campaignFlags & (GordonKeyTaken | ChurchMarked)) || (p->campaignFlags & SplitHeadCleared)) &&
           !(p->schoolFlags & ~(UINT16_MAX | RestoredSchoolFlags)) &&
           (!(p->schoolFlags & RestoredSchoolFlags) || (p->campaignFlags & SplitHeadCleared)) &&
           (!(p->schoolFlags & (GordonAddressMarked | GordonDoorUnlocked)) || (p->campaignFlags & GordonKeyTaken)) &&
           (!(p->schoolFlags & DahliaSeen) || (p->schoolFlags & ChurchFilmSeen)) &&
           (!(p->schoolFlags & (FlaurosTaken | DrawbridgeKeyTaken)) || (p->schoolFlags & DahliaSeen)) &&
           (!(p->schoolFlags & DrawbridgePowered) || (p->schoolFlags & DrawbridgeKeyTaken)) &&
           (!(p->schoolFlags & DrawbridgeLowered) || (p->schoolFlags & DrawbridgePowered)) &&
           !(p->lockerFlags & ~LockerFlags) &&
           p->shotgunLoaded <= initialAmmo && inventoryStoredAmount(&p->inventory, ItemShotgunShells) <= shellSupply(p->schoolFlags) &&
           (!(p->schoolFlags & ShotgunTaken) || (p->schoolFlags & ShotgunStallOpen)) &&
           (!(p->lockerFlags & LockerBodyFell) || (p->lockerFlags & CatLockerOpened)) &&
           (!(p->lockerFlags & LibraryReserveKeyTaken) || (p->lockerFlags & LockerBodyFell)) &&
           (!(p->lockerFlags & LibraryReserveUnlocked) || (p->lockerFlags & LibraryReserveKeyTaken)) &&
           (!(p->schoolFlags & RoofBallPlugged) || (p->flags & RubberBallHeld)) &&
           (!(p->schoolFlags & ClassroomDoorUnlocked) || (p->schoolFlags & ClassroomKeyTaken)) &&
           (!(p->schoolFlags & (RoofKeyFlushed | ClassroomKeyTaken)) ||
            (p->schoolFlags & RoofPuzzleFlags) == RoofPuzzleFlags);
}

static SlotState recordState(const Record *r, size_t size)
{
    if ((size >= 4 && !memcmp(r->magic, "SHC", 3)) ||
        (size >= 8 && !memcmp(r->magic, "SHGS", 4) &&
         r->version != SaveVersion && r->version != PreviousSaveVersion))
        return SlotObsolete;
    if (size != sizeof *r || memcmp(r->magic, "SHGS", 4) || r->stateBytes != sizeof r->state ||
        r->checksum != checksum(r, offsetof(Record, checksum)) || !valid(&r->state))
        return SlotDamaged;
    // Version 3 zeroed both reserved bytes and could never contain a handgun.
    if (r->version == PreviousSaveVersion &&
        (r->state.handgunLoaded || inventoryStoredAmount(&r->state.inventory, ItemHandgun)))
        return SlotDamaged;
    return SlotReady;
}

static FILE *openCopy(const char *dir, unsigned slot, unsigned copy, const char *mode)
{
    char path[64];
    int length = snprintf(path, sizeof path, "%s/note%02u%c.sav", dir, slot+1, 'a'+copy);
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
    size_t size = fread(r, 1, sizeof *r, file);
    SlotState state = fgetc(file) == EOF ? recordState(r, size) : SlotDamaged;
    bool failed = ferror(file);
    if (fclose(file) || failed) return SlotUnavailable;
    return state;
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
    *copy = a == SlotEmpty && b != SlotEmpty ? 1 : 0;
    if (a == SlotReady) return SlotReady;
    if (a == SlotObsolete || b == SlotObsolete) return SlotObsolete;
    return a == SlotEmpty && b == SlotEmpty ? SlotEmpty : SlotDamaged;
}

SlotState checkpointRead(const char *dir, unsigned slot, GameState *out)
{
    Record r;
    unsigned copy;
    SlotState state = latest(dir, slot, &r, &copy);
    if (state == SlotReady) *out = r.state;
    return state;
}

bool checkpointWrite(const char *dir, unsigned slot, const GameState *point)
{
    if (!valid(point)) return false;
    Record old;
    unsigned copy;
    SlotState state = latest(dir, slot, &old, &copy);
    if (state == SlotUnavailable) return false;
    Record r = {.magic = {'S','H','G','S'}, .version = SaveVersion, .stateBytes = sizeof r.state,
                .generation = state == SlotReady ? old.generation+1 : 1, .state = *point};
    r.checksum = checksum(&r, offsetof(Record, checksum));
    unsigned target = state == SlotEmpty ? 0 : 1-copy;
    FILE *file = openCopy(dir, slot, target, "wb");
    if (!file) return false;
    bool written = fwrite(&r, 1, sizeof r, file) == sizeof r;
    if (fclose(file) || !written) return false;
    return readCopy(dir, slot, target, &old) == SlotReady && !memcmp(&old, &r, sizeof r);
}
