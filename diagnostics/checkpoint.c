// SPDX-License-Identifier: GPL-3.0-only
// Run in an empty temporary working directory. This fixture uses synthetic poses.
#include "checkpoint.h"
#include "room.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void truncateCopy(const char *name, size_t keep)
{
    unsigned char *bytes = malloc(keep ? keep : 1);
    assert(bytes);
    FILE *f = fopen(name, "rb");
    assert(f && fread(bytes, 1, keep, f) == keep);
    assert(fclose(f) == 0);
    f = fopen(name, "wb");
    assert(f && fwrite(bytes, 1, keep, f) == keep);
    assert(fclose(f) == 0);
    free(bytes);
}

static size_t copySize(const char *name)
{
    FILE *file = fopen(name, "rb");
    assert(file && fseek(file, 0, SEEK_END) == 0);
    long size = ftell(file);
    assert(size > 0 && fclose(file) == 0);
    return (size_t)size;
}

static void writeLegacy(const GameState *point)
{
    struct {
        char magic[4];
        uint32_t generation;
        int32_t x, z;
        uint32_t ticks, saves;
        uint16_t yaw;
        uint8_t room, flags;
        uint32_t checksum;
    } record = {{'S','H','C','1'}, 1, point->x, point->z, point->ticks, point->saves,
                point->yaw, point->room, point->flags, 2166136261u};
    assert(sizeof record == 32);
    const unsigned char *bytes = (const unsigned char *)&record;
    for (unsigned i = 0; i < 28; i++) record.checksum = (record.checksum ^ bytes[i]) * 16777619u;
    FILE *file = fopen("note01a.sav", "wb");
    assert(file && fwrite(&record, sizeof record, 1, file) == 1 && fclose(file) == 0);
}

static void markVersionThree(const char *name)
{
    unsigned char record[344];
    FILE *file = fopen(name, "rb");
    assert(file && fread(record, sizeof record, 1, file) == 1 && fclose(file) == 0);
    record[4] = 3;
    uint32_t checksum = 2166136261u;
    for (unsigned i = 0; i < 340; i++) checksum = (checksum ^ record[i]) * 16777619u;
    memcpy(record+340, &checksum, sizeof checksum);
    file = fopen(name, "wb");
    assert(file && fwrite(record, sizeof record, 1, file) == 1 && fclose(file) == 0);
}

static bool same(const GameState *a, const GameState *b)
{
    return a->x == b->x && a->z == b->z && a->yaw == b->yaw && a->room == b->room &&
           a->flags == b->flags && a->saves == b->saves && a->ticks == b->ticks &&
           a->schoolFlags == b->schoolFlags && a->campaignFlags == b->campaignFlags &&
           a->lockerFlags == b->lockerFlags && a->shotgunLoaded == b->shotgunLoaded &&
           a->handgunLoaded == b->handgunLoaded &&
           a->equippedWeapon == b->equippedWeapon &&
           a->playerHealth == b->playerHealth && a->healthSaturation == b->healthSaturation &&
           a->difficulty == b->difficulty &&
           !memcmp(a->eventFlags, b->eventFlags, sizeof a->eventFlags) &&
           !memcmp(&a->inventory, &b->inventory, sizeof a->inventory);
}

int main(void)
{
    GameState first = { .x = 250000, .z = 576000, .yaw = 1024, .room = Infirmary, .playerHealth = MaxPlayerHealth,
                         .flags = PianoSolved | SilverHeld | LatchOpen | NotebookRead,
                         .saves = 1, .ticks = 3600 };
    GameState second = first, loaded;
    second.saves++;
    second.ticks += 600;
    second.flags |= DrinkHeld | KitHeld | ChemicalTaken | HandOpened | GoldHeld | TowerFlags | PictureCardHeld;
    second.playerHealth = 41*4096;
    second.healthSaturation = 123*4096;
    second.difficulty = DifficultyHard;
    second.equippedWeapon = ItemShotgun;
    second.schoolFlags = ShotgunTaken | ShotgunStallOpen | BasementShellsTaken;
    second.shotgunLoaded = 2;
    second.inventory = (Inventory){.slots = {
        {ItemHealthDrink, 1}, {ItemFirstAidKit, 2}, {ItemShotgunShells, 5},
        {ItemShotgun, 1}, {ItemPictureCard, 1}
    }};
    second.lockerFlags = CatLockerOpened | LockerBodyFell;
    gameSetEvent(&second, PhoneCallCompleted, true);
    gameSetEvent(&second, CardSlotInspected, true);
    gameSetEvent(&second, PictureCardDoorOpened, true);
    gameSetEvent(&second, WestHallUnlatched, true);

    for (unsigned i = 0; i < SaveSlots; i++) {
        assert(checkpointRead(".", i, &loaded) == SlotEmpty);
        assert(checkpointWrite(".", i, &first));
        assert(checkpointRead(".", i, &loaded) == SlotReady);
        assert(same(&loaded, &first));
    }
    assert(!checkpointWrite(".", SaveSlots, &first));
    assert(checkpointRead(".", SaveSlots, &loaded) == SlotUnavailable);

    size_t recordSize = copySize("note02a.sav");
    assert(recordSize == 344);
    for (size_t length = 0; length < recordSize; length++) {
        assert(checkpointWrite(".", 0, &second));
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(same(&loaded, &second));
        truncateCopy("note01b.sav", length);
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(same(&loaded, &first));
    }
    truncateCopy("note01a.sav", 3);
    assert(checkpointRead(".", 0, &loaded) == SlotDamaged);
    assert(checkpointWrite(".", 0, &second));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    assert(same(&loaded, &second));

    GameState invalid = first;
    invalid.flags = MoonPlaced;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid.flags = SunPlaced | ChemicalTaken | HandOpened;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid.flags = GoldHeld | ChemicalTaken;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid.flags = HandOpened;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid.flags = SilverHeld;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid = first;
    invalid.playerHealth = 0;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid = first;
    invalid.healthSaturation = AmpouleDuration+1;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid = first;
    invalid.equippedWeapon = ItemShotgun;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid = second;
    invalid.inventory.slots[1] = invalid.inventory.slots[0];
    assert(!checkpointWrite(".", 0, &invalid));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    assert(same(&loaded, &second));

    // A legitimate legacy copy is reported separately and can be overwritten.
    assert(remove("note01b.sav") == 0);
    writeLegacy(&first);
    assert(checkpointRead(".", 0, &loaded) == SlotObsolete);
    assert(checkpointWrite(".", 0, &second));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    assert(same(&loaded, &second));

    // A complete but corrupted newer write also falls back to the previous copy.
    assert(checkpointWrite(".", 0, &first));
    FILE *file = fopen("note01a.sav", "r+b");
    assert(file && fseek(file, -1, SEEK_END) == 0);
    int last = fgetc(file);
    assert(last != EOF && fseek(file, -1, SEEK_END) == 0);
    assert(fputc(last ^ 1, file) != EOF && fclose(file) == 0);
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    assert(same(&loaded, &second));
    inventoryRestore(&second.inventory);
    assert(inventoryAmount(ItemFirstAidKit) == 2);
    assert(inventoryAdd(ItemFirstAidKit, 1) && inventoryAmount(ItemFirstAidKit) == 3);
    assert(!inventoryAdd(ItemFirstAidKit, 255) && inventoryAmount(ItemFirstAidKit) == 3);
    assert(inventoryRemove(ItemFirstAidKit, 3) && inventoryAmount(ItemFirstAidKit) == 0);
    assert(inventoryAmount(ItemShotgunShells) == 5 && inventoryValid(inventoryCurrent()));
    assert(!inventoryRemove(ItemShotgunShells, 6) && inventoryAmount(ItemShotgunShells) == 5);
    markVersionThree("note02a.sav");
    assert(checkpointRead(".", 1, &loaded) == SlotReady && same(&loaded, &first));
    GameState withHandgun = second;
    withHandgun.inventory.slots[5] = (ItemStack){ItemHandgun, 1};
    withHandgun.inventory.slots[6] = (ItemStack){ItemHandgunBullets, 3};
    withHandgun.equippedWeapon = ItemHandgun;
    withHandgun.handgunLoaded = HandgunCapacity+1;
    assert(!checkpointWrite(".", 1, &withHandgun));
    withHandgun.handgunLoaded = 9;
    assert(checkpointWrite(".", 1, &withHandgun));
    assert(checkpointRead(".", 1, &loaded) == SlotReady && same(&loaded, &withHandgun));
    printf("Verified inventory stacking, removal, 11 slots, %zu interrupted lengths, checksum recovery and obsolete saves.\n", recordSize);
    puts("Verified migration from version 3 and independent magazines in version 4.");
    return 0;
}
