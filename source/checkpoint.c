#include "checkpoint.h"
#include "room.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Save record requires a little-endian host
#endif

// Both kinds use the same two-generation envelope. Only the active payload
// goes to disk, followed immediately by its checksum.
typedef struct {
    char magic[4];
    uint16_t version, bytes;
} Format;

static const Format gameFormat = {{'S','H','G','S'}, 9, sizeof(GameState)};
static const Format optionsFormat = {{'S','H','O','P'}, 1, sizeof(Settings)};
typedef struct {
    Format format;
    uint32_t generation;
    union { GameState game; Settings settings; };
} Record;
_Static_assert(sizeof(GameState) == 524 && offsetof(GameState, enemyAlive) == 332 &&
               sizeof(Settings) == 16 && offsetof(Record, game) == 12, "save record layout");

typedef struct {
    const Format *format;
    char name[9];
} Store;

static const Store options = {&optionsFormat, "diagopt"};

static Store notebook(unsigned slot)
{
    Store store = {.format = &gameFormat};
    snprintf(store.name, sizeof store.name, "diag%02u", slot+1);
    return store;
}

static size_t recordSize(const Store *store)
{
    return offsetof(Record, game) + store->format->bytes;
}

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
    // The player can lower Bullet Adjust after collecting a box.
    unsigned boxes = !!(flags & BasementShellsTaken)+!!(flags & BasementSpareShellsTaken);
    return boxes*ShotgunCapacity*settingsBulletLimit(EndingMask);
}

static bool validCompletion(Completion c)
{
    if (!c.clears) return !c.endings && !c.latest && !c.beam;
    return c.clears <= ClearLimit && !(c.endings & ~EndingMask) &&
           __builtin_popcount(c.endings) <= c.clears && (c.latest & c.endings) &&
           !(c.latest & (c.latest-1)) && c.beam <= 2;
}

// MAP7_S03 and MAP6_S02 record the ending. Ranking_PrepareSavegame
// retains the special items and uses all unlocked endings for the room keys.
bool checkpointNextFear(GameState *state, unsigned ending, unsigned score, unsigned optionsEndings)
{
    Completion c = state->completion;
    if (!validCompletion(c) || !ending || (ending & (ending-1)) || (ending & ~EndingMask) ||
        score > 100 || (optionsEndings & ~EndingMask)) return false;
    if (c.clears < ClearLimit) c.clears++;
    c.endings |= ending;
    c.latest = ending;
    c.beam = score == 100 ? 2 : score >= 80;
    optionsEndings |= c.endings;
    bool chainsaw = gameEvent(state, ChainsawFueled);
    bool drill = gameEvent(state, RockDrillFueled);
    int difficulty = state->difficulty;
    gameStateInit(state);
    state->difficulty = difficulty;
    state->completion = c;
    gameSetEvent(state, ChainsawFueled, chainsaw);
    gameSetEvent(state, RockDrillFueled, drill);
    gameSetEvent(state, GasolineUnlocked, true);
    gameSetEvent(state, KatanaRoomUnlocked, (optionsEndings & (EndingGoodPlus | EndingGood)) &&
                                          (optionsEndings & (EndingBadPlus | EndingBad)));
    gameSetEvent(state, ChannelingStoneUnlocked, optionsEndings & EndingGoodPlus);
    return true;
}

// Save menu labels and accepted notebook locations share the same bounds.
const char *checkpointLocation(const GameState *p)
{
    static const struct {
        RoomId room;
        int16_t left, right, nearZ, farZ;
        const char *label;
    } sites[] = {
        {Cafe, 4, 5, 265, 267, "Cafe 5to2"},
        {Infirmary, 52, 66, 133, 147, "Infirmary"},
        {GordonHouse, 114, 117, 297, 300, "Gordon house"},
        {BalkanChurch, 17, 20, 13, 15, "Balkan Church"},
        {BridgeControl, -46, -42, 345, 347, "Orridge Bridge"}
    };
    if (gameIsClearSave(p)) return "Next Fear";
    // MAP0_S01 clears both the conversation and battle flags when the flyer dies.
    if (p->room == Cafe && (gameEvent(p,50) || !(gameEvent(p,49) || gameEvent(p,48)))) return NULL;
    if ((p->room == GordonHouse || p->room == BridgeControl) && !(p->campaignFlags & SplitHeadCleared))
        return NULL;
    if (p->room == BalkanChurch && !(p->schoolFlags & ChurchFilmSeen)) return NULL;
    for (unsigned i = 0; i < sizeof sites/sizeof *sites; i++) {
        if (p->room == sites[i].room && p->x >= sites[i].left*4096 && p->x <= sites[i].right*4096 &&
            p->z >= sites[i].nearZ*4096 && p->z <= sites[i].farZ*4096) return sites[i].label;
    }
    return NULL;
}

static bool validGame(const GameState *p)
{
    if (!validCompletion(p->completion) || p->kills.fighting > KillLimit || p->kills.shooting > KillLimit ||
        p->difficulty < DifficultyEasy || p->difficulty > DifficultyHard) return false;
    if (gameIsClearSave(p)) {
        if (p->saves || p->ticks || p->kills.shooting || p->kills.fighting ||
            !gameEvent(p, GasolineUnlocked) || p->playerHealth != MaxPlayerHealth ||
            p->healthSaturation || p->flags || p->schoolFlags || p->campaignFlags || p->lockerFlags ||
            p->itemToggles || p->equippedWeapon || p->handgunLoaded || p->rifleLoaded || p->shotgunLoaded ||
            p->paperMapFlags || p->x || p->z || p->yaw) return false;
        for (unsigned i = 0; i < EnemyMapCount; i++)
            if (p->enemyAlive[i] != UINT32_MAX) return false;
        // Only the five carried unlock flags can cross the campaign boundary.
        for (unsigned i = 0; i < GameEventWords; i++) {
            unsigned mask = i == 1 ? (1u << (KatanaRoomUnlocked%32)) | (1u << (ChannelingStoneUnlocked%32)) |
                                     (1u << (ChainsawFueled%32)) | (1u << (GasolineUnlocked%32)) :
                            i == RockDrillFueled/32 ? 1u << (RockDrillFueled%32) : 0;
            if (p->eventFlags[i] & ~mask) return false;
        }
        return !memcmp(&p->inventory, &(Inventory){0}, sizeof p->inventory);
    }
    unsigned initialAmmo = p->schoolFlags & ShotgunTaken ? ShotgunCapacity : 0;
    return checkpointLocation(p) && p->yaw < 4096 && p->saves &&
           p->playerHealth > 0 && p->playerHealth <= MaxPlayerHealth &&
           p->healthSaturation >= 0 && p->healthSaturation <= AmpouleDuration &&
           (p->equippedWeapon == ItemNone ||
            (inventoryItemKind(p->equippedWeapon) == ItemWeapon &&
             inventoryStoredAmount(&p->inventory, p->equippedWeapon))) &&
           p->handgunLoaded <= (inventoryStoredAmount(&p->inventory, ItemHandgun) ? HandgunCapacity : 0) &&
           p->rifleLoaded <= (inventoryStoredAmount(&p->inventory, ItemHuntingRifle) ? RifleCapacity : 0) &&
           (!inventoryStoredAmount(&p->inventory, ItemHyperBlaster) || gameBlasterUnlocked(p)) &&
           !(p->paperMapFlags & ~0x00fffffeu) && inventoryValid(&p->inventory) &&
           (!!inventoryStoredAmount(&p->inventory, ItemShotgun) == !!(p->schoolFlags & ShotgunTaken)) &&
           !(p->campaignFlags & ~(SplitHeadCleared | GordonKeyTaken | ChurchMarked)) &&
           !(p->itemToggles & ~(RadioOn | FlashlightOff)) &&
           inventoryStoredAmount(&p->inventory, ItemFlashlight) <= 1 &&
           inventoryStoredAmount(&p->inventory, ItemPocketRadio) <= 1 &&
           (!(p->itemToggles & RadioOn) || inventoryStoredAmount(&p->inventory, ItemPocketRadio)) &&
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

static bool validSettings(const Settings *s)
{
    return s->brightness <= 7 && s->controller < ControllerPresets &&
           s->autoLoad <= 1 && s->mono <= 1 && s->bgm <= VolumeSteps && s->se <= VolumeSteps &&
           s->weaponSwitch <= 1 && s->reverseView <= 1 && s->reverseRetreat <= 1 &&
           s->reverseRun <= 1 && s->autoAim <= 1 &&
           (s->blood == BloodNormal || s->blood == BloodGreen ||
            s->blood == BloodViolet || s->blood == BloodBlack) &&
           !(s->endings & ~EndingMask) && s->selfView <= !!s->endings &&
           s->bulletMultiplier && s->bulletMultiplier <= settingsBulletLimit(s->endings) &&
           !s->reserved;
}

static FILE *openCopy(const char *dir, const Store *store, unsigned copy, const char *mode)
{
    char path[64];
    int length = snprintf(path, sizeof path, "%s/%s%c.sav", dir, store->name, 'a'+copy);
    if (length < 0 || (size_t)length >= sizeof path) {
        errno = EINVAL;
        return NULL;
    }
    return fopen(path, mode);
}

static SlotState readCopy(const char *dir, const Store *store, unsigned copy, Record *r)
{
    FILE *file = openCopy(dir, store, copy, "rb");
    if (!file) return errno == ENOENT ? SlotEmpty : SlotUnavailable;
    uint32_t hash;
    size_t size = fread(r, 1, recordSize(store), file);
    bool complete = size == recordSize(store) && fread(&hash, sizeof hash, 1, file) == 1 && fgetc(file) == EOF;
    bool failed = ferror(file);
    if (fclose(file) || failed) return SlotUnavailable;
    if (store->format == &gameFormat && size >= 4 && !memcmp(r->format.magic, "SHC", 3)) return SlotObsolete;
    if (size < sizeof(Format) || memcmp(r->format.magic, store->format->magic, 4)) return SlotDamaged;
    if (r->format.version < store->format->version) return SlotObsolete;
    if (!complete || memcmp(&r->format, store->format, sizeof(Format)) || hash != checksum(r, size))
        return SlotDamaged;
    bool valid = store->format == &gameFormat ? validGame(&r->game) : validSettings(&r->settings);
    return valid ? SlotReady : SlotDamaged;
}

// Keep the last verified generation intact until its replacement has closed
// and can be read back from the volume.
static SlotState latest(const char *dir, const Store *store, Record *out, unsigned *copy)
{
    Record other;
    SlotState a = readCopy(dir, store, 0, out), b = readCopy(dir, store, 1, &other);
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

// The generation spans all notebook slots, so Continue follows the latest
// successful write even if another run has a higher in-game save count.
static int findLatest(const char *dir, GameState *out, uint32_t *generation)
{
    int selected = -1;
    *generation = 0;
    for (unsigned i = 0; i < SaveSlots; i++) {
        Store store = notebook(i);
        Record r;
        unsigned copy;
        if (latest(dir, &store, &r, &copy) != SlotReady) continue;
        if (selected >= 0 && (int32_t)(r.generation-*generation) <= 0) continue;
        *generation = r.generation;
        selected = i;
        if (out) *out = r.game;
    }
    return selected;
}

int checkpointLatest(const char *dir, GameState *out)
{
    uint32_t generation;
    return findLatest(dir, out, &generation);
}

static bool writeRecord(const char *dir, const Store *store, Record *record)
{
    Record old;
    unsigned copy;
    SlotState state = latest(dir, store, &old, &copy);
    if (state == SlotUnavailable) return false;
    record->format = *store->format;
    uint32_t generation = state == SlotReady ? old.generation : 0;
    if (store->format == &gameFormat) {
        uint32_t last;
        if (findLatest(dir, NULL, &last) >= 0 && (state != SlotReady || (int32_t)(last-generation) > 0))
            generation = last;
    }
    record->generation = generation+1;
    size_t size = recordSize(store);
    uint32_t hash = checksum(record, size);
    unsigned target = state == SlotEmpty ? 0 : 1-copy;
    FILE *file = openCopy(dir, store, target, "wb");
    if (!file) return false;
    bool written = fwrite(record, 1, size, file) == size && fwrite(&hash, sizeof hash, 1, file) == 1;
    if (fclose(file) || !written) return false;
    return readCopy(dir, store, target, &old) == SlotReady && !memcmp(&old, record, size);
}

SlotState checkpointRead(const char *dir, unsigned slot, GameState *out)
{
    if (slot >= SaveSlots) return SlotUnavailable;
    Store store = notebook(slot);
    Record r;
    unsigned copy;
    SlotState state = latest(dir, &store, &r, &copy);
    if (state == SlotReady) *out = r.game;
    return state;
}

bool checkpointWrite(const char *dir, unsigned slot, const GameState *point)
{
    if (slot >= SaveSlots || !validGame(point)) return false;
    Store store = notebook(slot);
    Record r = {.game = *point};
    return writeRecord(dir, &store, &r);
}

SlotState settingsRead(const char *dir, Settings *out)
{
    Record r;
    unsigned copy;
    SlotState state = latest(dir, &options, &r, &copy);
    *out = state == SlotReady ? r.settings : settingsDefaults(0);
    return state;
}

bool settingsWrite(const char *dir, const Settings *settings)
{
    if (!validSettings(settings)) return false;
    Record r = {.settings = *settings};
    return writeRecord(dir, &options, &r);
}
