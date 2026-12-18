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

static void writePrevious(const char *name, unsigned version)
{
    unsigned char record[536];
    size_t size = version == 8 ? 520 : version == 7 ? 512 : version == 6 ? 508 : 328;
    FILE *file = fopen(name, "rb");
    assert(file && fread(record, size+16, 1, file) == 1 && fclose(file) == 0);
    record[4] = version;
    record[6] = size & 255;
    record[7] = size >> 8;
    uint32_t checksum = 2166136261u;
    for (unsigned i = 0; i < size+12; i++) checksum = (checksum ^ record[i]) * 16777619u;
    memcpy(record+size+12, &checksum, sizeof checksum);
    file = fopen(name, "wb");
    assert(file && fwrite(record, size+16, 1, file) == 1 && fclose(file) == 0);
}

static bool same(const GameState *a, const GameState *b)
{
    return a->x == b->x && a->z == b->z && a->yaw == b->yaw && a->room == b->room &&
           !memcmp(&a->kills, &b->kills, sizeof a->kills) &&
           !memcmp(&a->completion, &b->completion, sizeof a->completion) &&
           a->flags == b->flags && a->saves == b->saves && a->ticks == b->ticks &&
           a->schoolFlags == b->schoolFlags && a->campaignFlags == b->campaignFlags &&
           a->lockerFlags == b->lockerFlags && a->shotgunLoaded == b->shotgunLoaded &&
           a->handgunLoaded == b->handgunLoaded && a->rifleLoaded == b->rifleLoaded &&
           a->itemToggles == b->itemToggles &&
           a->equippedWeapon == b->equippedWeapon &&
           a->playerHealth == b->playerHealth && a->healthSaturation == b->healthSaturation &&
           a->difficulty == b->difficulty && a->paperMapFlags == b->paperMapFlags &&
           !memcmp(a->eventFlags, b->eventFlags, sizeof a->eventFlags) &&
           !memcmp(a->enemyAlive, b->enemyAlive, sizeof a->enemyAlive) &&
           !memcmp(&a->inventory, &b->inventory, sizeof a->inventory);
}

int main(void)
{
    GameState first;
    gameStateInit(&first);
    for (unsigned map = 0; map < EnemyMapCount; map++) assert(first.enemyAlive[map] == UINT32_MAX);
    first.x = 250000;
    first.z = 576000;
    first.yaw = 1024;
    first.room = Infirmary;
    first.flags = PianoSolved | SilverHeld | LatchOpen | NotebookRead;
    first.saves = 1;
    first.ticks = 3600;
    GameState second = first, loaded;
    second.saves++;
    second.kills = (KillCounts){13,32};
    second.paperMapFlags = 0x1fe2;
    second.ticks += 600;
    second.flags |= DrinkHeld | KitHeld | ChemicalTaken | HandOpened | GoldHeld | TowerFlags | PictureCardHeld;
    second.itemToggles = RadioOn | FlashlightOff;
    second.playerHealth = 41*4096;
    second.healthSaturation = 123*4096;
    second.difficulty = DifficultyHard;
    second.enemyAlive[MapSchoolGround] &= ~(1u<<2);
    second.enemyAlive[MapOtherworldGround] &= ~(1u<<3);
    second.enemyAlive[EnemyMapCount-1] &= ~(1u<<31);
    second.equippedWeapon = ItemShotgun;
    second.schoolFlags = ShotgunTaken | ShotgunStallOpen | BasementShellsTaken;
    second.shotgunLoaded = 2;
    second.inventory = (Inventory){.slots = {
        {ItemHealthDrink, 1}, {ItemFirstAidKit, 2}, {ItemShotgunShells, 5},
        {ItemShotgun, 1}, {ItemPictureCard, 1}, {ItemPocketRadio, 1}
    }};
    second.lockerFlags = CatLockerOpened | LockerBodyFell;
    gameSetEvent(&second, PhoneCallCompleted, true);
    gameSetEvent(&second, CardSlotInspected, true);
    gameSetEvent(&second, PictureCardDoorOpened, true);
    gameSetEvent(&second, WestHallUnlatched, true);
    gameSetEvent(&second, 1225, true); // Music room arrows.
    gameSetEvent(&second, 1270, true); // Piano sign.

    assert(checkpointLatest(".", &loaded) == -1);
    for (unsigned i = 0; i < SaveSlots; i++) {
        assert(checkpointRead(".", i, &loaded) == SlotEmpty);
        assert(checkpointWrite(".", i, &first));
        assert(checkpointLatest(".", &loaded) == (int)i);
        assert(checkpointRead(".", i, &loaded) == SlotReady);
        assert(same(&loaded, &first));
    }
    assert(!checkpointWrite(".", SaveSlots, &first));
    assert(checkpointRead(".", SaveSlots, &loaded) == SlotUnavailable);

    size_t recordSize = copySize("note02a.sav");
    assert(recordSize == 540);
    for (size_t length = 0; length < recordSize; length++) {
        assert(checkpointWrite(".", 0, &second));
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(same(&loaded, &second));
        assert(checkpointLatest(".", &loaded) == 0 && same(&loaded, &second));
        truncateCopy("note01b.sav", length);
        assert(checkpointLatest(".", &loaded) == SaveSlots-1 && same(&loaded, &first));
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(same(&loaded, &first));
    }
    truncateCopy("note01a.sav", 3);
    assert(checkpointRead(".", 0, &loaded) == SlotDamaged);
    assert(checkpointWrite(".", 0, &second));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    assert(same(&loaded, &second));

    GameState invalid = first;
    invalid.itemToggles = RadioOn;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid.itemToggles = 4;
    assert(!checkpointWrite(".", 0, &invalid));
    invalid = first;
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
    writePrevious("note02a.sav", 3);
    writePrevious("note03a.sav", 4);
    assert(checkpointRead(".", 1, &loaded) == SlotObsolete);
    assert(checkpointRead(".", 2, &loaded) == SlotObsolete);
    writePrevious("note03a.sav", 5);
    assert(checkpointRead(".", 2, &loaded) == SlotObsolete);
    assert(checkpointWrite(".", 1, &first));
    writePrevious("note02b.sav", 6);
    assert(checkpointRead(".", 1, &loaded) == SlotObsolete);
    assert(checkpointWrite(".", 2, &first));
    writePrevious("note03b.sav", 7);
    assert(checkpointRead(".", 2, &loaded) == SlotObsolete);
    assert(checkpointWrite(".", 1, &first));
    writePrevious("note02b.sav", 8);
    assert(checkpointRead(".", 1, &loaded) == SlotObsolete);
    GameState withHandgun = second;
    withHandgun.inventory.slots[6] = (ItemStack){ItemHandgun, 1};
    withHandgun.inventory.slots[7] = (ItemStack){ItemHandgunBullets, 3};
    withHandgun.equippedWeapon = ItemHandgun;
    withHandgun.handgunLoaded = HandgunCapacity+1;
    assert(!checkpointWrite(".", 1, &withHandgun));
    withHandgun.handgunLoaded = 9;
    assert(checkpointWrite(".", 1, &withHandgun));
    assert(checkpointRead(".", 1, &loaded) == SlotReady && same(&loaded, &withHandgun));
    GameState mixed = withHandgun;
    mixed.rifleLoaded = 3;
    assert(!checkpointWrite(".", 1, &mixed));
    mixed.inventory.slots[8] = (ItemStack){ItemHuntingRifle, 1};
    mixed.inventory.slots[9] = (ItemStack){ItemRifleShells, 5};
    mixed.equippedWeapon = ItemHuntingRifle;
    assert(checkpointWrite(".", 1, &mixed));
    assert(checkpointRead(".", 1, &loaded) == SlotReady && same(&loaded, &mixed));
    mixed.rifleLoaded = RifleCapacity+1;
    assert(!checkpointWrite(".", 1, &mixed));
    GameState special = second;
    special.equippedWeapon = ItemHyperBlaster;
    special.inventory.slots[6] = (ItemStack){ItemHyperBlaster, 1};
    assert(!checkpointWrite(".", 1, &special));
    special.completion = (Completion){1,EndingGood,EndingGood,2};
    assert(!checkpointWrite(".", 1, &special));
    for (unsigned tier = 0; tier < 3; tier++) {
        special.completion = (Completion){1,EndingUfo,EndingUfo,tier};
        assert(checkpointWrite(".", 1, &special));
        assert(checkpointRead(".", 1, &loaded) == SlotReady && same(&loaded, &special));
    }
    const ItemId melee[] = {ItemSteelPipe, ItemKitchenKnife, ItemHammer, ItemKatana, ItemAxe, ItemChainsaw, ItemRockDrill};
    for (unsigned i = 0; i < sizeof melee/sizeof *melee; i++) {
        GameState equipped = second;
        equipped.equippedWeapon = melee[i];
        assert(!checkpointWrite(".", 1, &equipped));
        equipped.inventory.slots[6] = (ItemStack){melee[i], 1};
        assert(checkpointWrite(".", 1, &equipped));
        assert(checkpointRead(".", 1, &loaded) == SlotReady && same(&loaded, &equipped));
        equipped.equippedWeapon = ItemShotgunShells;
        assert(!checkpointWrite(".", 1, &equipped));
    }
    GameState adjusted = second;
    adjusted.inventory.slots[2].count = 36;
    assert(checkpointWrite(".", 2, &adjusted));
    assert(checkpointRead(".", 2, &loaded) == SlotReady && same(&loaded, &adjusted));
    adjusted.inventory.slots[2].count++;
    assert(!checkpointWrite(".", 2, &adjusted));
    for (unsigned mult = 1; mult <= 6; mult++) {
        for (unsigned easy = 0; easy < 2; easy++) {
            unsigned scale = easy && mult < 2 ? 2 : mult;
            inventoryRestore(&(Inventory){0});
            assert(inventoryCollect((ItemStack){ItemHandgunBullets, 15}, mult, easy));
            assert(inventoryCollect((ItemStack){ItemShotgunShells, 6}, mult, easy));
            assert(inventoryCollect((ItemStack){ItemHealthDrink, 1}, mult, easy));
            assert(inventoryAmount(ItemShotgunShells) == 6*scale);
            assert(inventoryAmount(ItemHandgunBullets) == 15*scale);
            assert(inventoryAmount(ItemHealthDrink) == 1);
        }
    }
    GameState cleared = second;
    gameSetEvent(&cleared, RockDrillFueled, true);
    assert(!checkpointNextFear(&cleared, 3, 0, 0));
    assert(!checkpointNextFear(&cleared, EndingGood, 101, 0));
    assert(checkpointNextFear(&cleared, EndingBad, 79, 0));
    assert(gameIsClearSave(&cleared) && cleared.completion.clears == 1 && !cleared.completion.beam);
    assert(gameEvent(&cleared, GasolineUnlocked) && gameEvent(&cleared, RockDrillFueled));
    assert(!gameEvent(&cleared, ChannelingStoneUnlocked) && !gameEvent(&cleared, KatanaRoomUnlocked));
    assert(!cleared.ticks && !cleared.saves && !cleared.kills.fighting && !cleared.kills.shooting);
    assert(checkpointNextFear(&cleared, EndingGoodPlus, 80, 0));
    assert(cleared.completion.beam == 1 && cleared.completion.latest == EndingGoodPlus);
    assert(gameEvent(&cleared, ChannelingStoneUnlocked) && gameEvent(&cleared, KatanaRoomUnlocked));
    assert(checkpointWrite(".", 4, &cleared));
    assert(checkpointRead(".", 4, &loaded) == SlotReady && same(&cleared, &loaded));
    gameSetEvent(&loaded, PhoneCallCompleted, true);
    assert(!checkpointWrite(".", 4, &loaded));
    for (unsigned i=0; i<120; i++) assert(checkpointNextFear(&cleared, EndingUfo, 100, 0));
    assert(cleared.completion.clears == 99 && cleared.completion.beam == 2);
    assert(cleared.completion.endings == (EndingGoodPlus|EndingBad|EndingUfo));
    GameState next = second;
    next.completion = cleared.completion;
    next.kills.shooting = next.kills.fighting = KillLimit;
    assert(checkpointWrite(".", 6, &next));
    assert(checkpointRead(".", 6, &loaded) == SlotReady && same(&next, &loaded));
    next.kills.shooting++;
    assert(!checkpointWrite(".", 6, &next));
    assert(checkpointWrite(".", 5, &first));
    assert(checkpointLatest(".", &loaded) == 5 && same(&loaded, &first));
    GameState cafe;
    gameStateInit(&cafe);
    cafe.room = Cafe;
    cafe.x = 18784;
    cafe.z = 1089126;
    cafe.saves = 1;
    cafe.flags = NotebookRead;
    cafe.inventory.slots[0] = (ItemStack){ItemHandgun, 1};
    cafe.handgunLoaded = 15;
    assert(!checkpointWrite(".", 0, &cafe));
    gameSetEvent(&cafe, 49, true);
    assert(!strcmp(checkpointLocation(&cafe), "Cafe 5to2"));
    assert(checkpointWrite(".", 0, &cafe));
    assert(checkpointRead(".", 0, &loaded)==SlotReady && same(&cafe, &loaded));
    gameSetEvent(&cafe, 50, true);
    assert(!checkpointWrite(".", 0, &cafe));
    gameSetEvent(&cafe, 50, false);
    gameSetEvent(&cafe, 49, false);
    gameSetEvent(&cafe, 48, true);
    assert(checkpointWrite(".", 0, &cafe));
    cafe.z = 270*4096;
    assert(!checkpointWrite(".", 0, &cafe));
    printf("Verified inventory stacking, removal, 11 slots, %zu interrupted lengths, checksum recovery and obsolete saves.\n", recordSize);
    puts("Verified independent magazines and enemy masks and paper maps and radio/light switches and Next Fear in version 9. Versions 3 through 8 are obsolete.");
    return 0;
}
