// SPDX-License-Identifier: GPL-3.0-only
// Adapted from the school pickup events, Event_ItemTake and Gfx_PickupItemAnimate.
// Copyright (C) 2026 shdecompilations
#include "vram_layout.h"
#include <nds.h>
#include "arena.h"
#include <string.h>
#include <stdlib.h>
#include "map_layout.h"
#include "radio.h"
#include "room_prop.h"
#include "pickup.h"
#include "field_event.h"
#include "glyph.h"
#include "statue.h"
#include "shotgun_stall.h"
#include "weapon.h"
#include "options.h"
#include "dahlia.h"

typedef struct {
    int16_t x, y, z;
    uint8_t u, v;
    uint32_t normal;
} Corner;

typedef struct {
    bool loaded;
    Glyph glyphs[64];
    uint16_t glyphCount, messageLength;
    unsigned textureAddress, paletteAddress;
} Model;

static Corner silverCorners[156*3], drinkCorners[124*3], kitCorners[76*3];
static Corner chemicalCorners[188*3], goldCorners[156*3];
static Corner lobbyKitCorners[76*3], lobbyBulletCorners[44*3], cardCorners[4*3];
static Corner ballCorners[352*3], classroomKeyCorners[248*3], libraryKeyCorners[180*3];
static Corner ampouleCorners[126*3], shellCorners[92*3], shotgunCorners[160*3], gordonKeyCorners[212*3];
static Corner flaurosCorners[92*3], drawbridgeKeyCorners[120*3];
static const struct {
    int x, z;
    unsigned flag;
    Corner *corners;
    size_t cornerCount;
} pickups[] = {
    [SilverMedallion] = {-404684, 93388, SilverHeld, silverCorners, sizeof silverCorners/sizeof(Corner)},
    [HealthDrink] = {250961, 586956, DrinkHeld, drinkCorners, sizeof drinkCorners/sizeof(Corner)},
    [FirstAidKit] = {247971, 583680, KitHeld, kitCorners, sizeof kitCorners/sizeof(Corner)},
    [Chemical] = {0, 0, ChemicalTaken, chemicalCorners, sizeof chemicalCorners/sizeof(Corner)},
    [GoldMedallion] = {0, 0, GoldHeld, goldCorners, sizeof goldCorners/sizeof(Corner)},
    [LobbyKit] = {402227, 573849, LobbyKitHeld, lobbyKitCorners, sizeof lobbyKitCorners/sizeof(Corner)},
    [LobbyBullets] = {399441, 567705, LobbyBulletsHeld, lobbyBulletCorners, sizeof lobbyBulletCorners/sizeof(Corner)},
    [PictureCard] = {0, 0, PictureCardHeld, cardCorners, sizeof cardCorners/sizeof(Corner)},
    [RubberBall] = {0, 0, RubberBallHeld, ballCorners, sizeof ballCorners/sizeof(Corner)},
    // MAP1_S02 point 103.
    [ClassroomKey] = {-66355, -211353, 0, classroomKeyCorners, sizeof classroomKeyCorners/sizeof(Corner)},
    // MAP1_S03 point 82.
    [LibraryReserveKey] = {-247070, 82862, 0, libraryKeyCorners, sizeof libraryKeyCorners/sizeof(Corner)},
    // MAP1_S02 points 107–109. Both shell boxes share the inspection model.
    [BasementAmpoule] = {78028, -238223, BasementAmpouleTaken, ampouleCorners, sizeof ampouleCorners/sizeof(Corner)},
    [BasementShells] = {78438, -236462, BasementShellsTaken, shellCorners, sizeof shellCorners/sizeof(Corner)},
    [BasementSpareShells] = {78233, -235110, BasementSpareShellsTaken, shellCorners, sizeof shellCorners/sizeof(Corner)},
    [RestroomShotgun] = {73318, 243712, ShotgunTaken, shotgunCorners, sizeof shotgunCorners/sizeof(Corner)},
    // MAP1_S06 point 10.
    [GordonKey] = {85606, -70696, 0, gordonKeyCorners, sizeof gordonKeyCorners/sizeof(Corner)},
    // MAP2_S01 point 1 shares a single facing trigger between the altar items.
    [Flauros] = {0, 0, FlaurosTaken, flaurosCorners, sizeof flaurosCorners/sizeof(Corner)},
    [DrawbridgeKey] = {0, 0, DrawbridgeKeyTaken, drawbridgeKeyCorners, sizeof drawbridgeKeyCorners/sizeof(Corner)},
};
// Original item IDs and Event_CommonItemTake quantities. Each pickup
// keeps its own world flag even when several pickups stack in one slot.
static const ItemStack rewards[] = {
    [SilverMedallion] = {ItemSilverMedallion, 1},
    [HealthDrink] = {ItemHealthDrink, 1},
    [FirstAidKit] = {ItemFirstAidKit, 1},
    [Chemical] = {ItemChemical, 1},
    [GoldMedallion] = {ItemGoldMedallion, 1},
    [LobbyKit] = {ItemFirstAidKit, 1},
    [LobbyBullets] = {ItemHandgunBullets, 15},
    [PictureCard] = {ItemPictureCard, 1},
    [RubberBall] = {ItemRubberBall, 1},
    [ClassroomKey] = {ItemClassroomKey, 1},
    [LibraryReserveKey] = {ItemLibraryReserveKey, 1},
    [BasementAmpoule] = {ItemAmpoule, 1},
    [BasementShells] = {ItemShotgunShells, 6},
    [BasementSpareShells] = {ItemShotgunShells, 6},
    [RestroomShotgun] = {ItemShotgun, 1},
    [GordonKey] = {ItemGordonKey, 1},
    [Flauros] = {ItemFlauros, 1},
    [DrawbridgeKey] = {ItemDrawbridgeKey, 1},
};
_Static_assert(sizeof rewards/sizeof rewards[0] == sizeof pickups/sizeof pickups[0],
               "each room pickup has an inventory reward");
static Model models[sizeof pickups/sizeof pickups[0]];
static uint16_t fontPalette[16];
static enum { Inactive, Stopping, Kneeling, Preparing, Inspecting, Rising, LatchNotice,
              EmptyShelfNotice, EmptyHandNotice, BoilerStopping, BoilerPrompt,
              BoilerStarting, BoilerNoEffect, BoilerRunning, TowerInsideNotice, LobbyFanNotice, ScatteredCardsNotice,
              WestLatchNotice, WestLockedNotice, SchoolDoorNotice } phase;
static PickupItem activeItem;
static unsigned ticks, selected, flash, shown;

typedef struct {
    int32_t x, z;
    uint16_t required, flag;
    ItemStack reward;
    uint8_t page, model;
} FieldEntry;
_Static_assert(sizeof(FieldEntry) == 16, "field pickup record");

typedef struct {
    Model model;
    unsigned count;
    Corner *corners;
} FieldModel;

static struct {
    GameState *state;
    FieldEntry entries[FieldPickupEnd-FieldPickupBatch];
    FieldModel *models;
    MapArt *preview;
    unsigned count, modelCount, selected;
} field;

static const Model *pickupModel(PickupItem item)
{
    if (item == FieldPickup) return &field.models[field.entries[field.selected].model].model;
    return &models[item == BasementSpareShells ? BasementShells : item];
}

static Glyph latchGlyphs[24], emptyShelfGlyphs[24], emptyHandGlyphs[48], towerDoorGlyphs[24];
static uint16_t latchCount, emptyShelfCount, emptyHandCount, towerDoorCount;
static Glyph scatteredCardsGlyphs[24], fanGlyphs[2][48];
static uint16_t scatteredCardsCount;
static uint16_t fanCount[2];
static unsigned fanPage;
static Glyph westDoorGlyphs[2][24];
static uint16_t westDoorCount[2];
static Glyph schoolDoorGlyphs[DoorMessageCount][48];
static uint16_t schoolDoorCount[DoorMessageCount];
static DoorMessage doorMessage;
static unsigned pendingDoorFlag;
static Glyph boilerQuestion[48], boilerNoEffect[24], boilerRunning[24];
static uint16_t boilerCount, boilerLength, boilerNoEffectCount, boilerRunningCount;
// MAP1_S00 callbacks 18 and 19, measured from switch confirmation.
enum { BoilerBlinkAge = 63, BoilerStartAge = 276, BoilerPowerAge = 279, BoilerFinishAge = 372 };

// prompt_data embeds the same 1ST/FONT16.TIM palette in every prompt.
// A New Game may read door notices before loading any inspection models.
static bool readPrompt(FILE *file, Glyph *glyphs, unsigned count)
{
    static bool ready;
    uint16_t palette[16];
    if (!fread(palette, sizeof palette, 1, file) ||
        (ready && memcmp(palette, fontPalette, sizeof palette)) ||
        !glyphsRead(file, glyphs, count)) return false;
    if (!ready) {
        memcpy(fontPalette, palette, sizeof palette);
        ready = true;
    }
    return true;
}

static bool readModel(FILE *file, Model *m, Corner *corners, unsigned count,
                      unsigned textureOffset, unsigned palette)
{
    if ((count && fread(corners, sizeof(Corner), count, file) != count) ||
        fread(&m->glyphCount, 2, 1, file) != 1 || m->glyphCount > 64 ||
        fread(&m->messageLength, 2, 1, file) != 1 ||
        !m->messageLength || m->messageLength >= m->glyphCount ||
        !readPrompt(file, m->glyphs, m->glyphCount))
        return false;
    m->loaded = true;
    m->textureAddress = textureOffset >> 3;
    m->paletteAddress = palette * 2;
    return true;
}

bool pickupLoad(FILE *file, PickupItem item, unsigned textureOffset, unsigned palette)
{
    if ((unsigned)item >= FieldPickup) return false;
    return readModel(file, &models[item], pickups[item].corners, pickups[item].cornerCount, textureOffset, palette);
}

void pickupUnloadField(void)
{
    if (activeItem == FieldPickup) {
        pickupCancel();
        activeItem = SilverMedallion;
    }
    for (unsigned i = 0; i < field.modelCount; i++) free(field.models[i].corners);
    free(field.models);
    memset(&field, 0, sizeof field);
}

bool pickupLoadField(FILE *file, GameState *state)
{
    struct { char magic[4]; uint16_t entries, models; } h;
    pickupUnloadField();
    if (!file || !state || !fread(&h,sizeof h,1,file) || memcmp(h.magic,"SHPI",4) ||
        !h.entries || h.entries > sizeof field.entries/sizeof *field.entries ||
        !h.models || h.models > h.entries ||
        fread(field.entries,sizeof(FieldEntry),h.entries,file) != h.entries) return false;
    for (unsigned i = 0; i < h.entries; i++) {
        const FieldEntry *entry = &field.entries[i];
        if (!entry->flag || entry->flag >= GameEventWords*32 || entry->required >= GameEventWords*32 ||
            entry->flag == entry->required || !roomPointValid(entry->x, entry->z) ||
            entry->model >= h.models ||
            (entry->page ? entry->page >= PaperLimit || entry->reward.id || entry->reward.count != 1 :
                           !inventoryStackValid(entry->reward.id, entry->reward.count))) return false;
        for (unsigned j = 0; j < i; j++)
            if (field.entries[j].flag == entry->flag) return false;
    }
    field.models = calloc(h.models,sizeof(FieldModel));
    if (!field.models) return false;
    field.modelCount = h.models;
    unsigned slot = 0;
    for (unsigned i = 0; i < h.models; i++) {
        FieldModel *m = field.models+i;
        uint16_t count;
        if (!fread(&count,sizeof count,1,file) || count > 3*352 || count%3) goto failed;
        bool referenced = false;
        for (unsigned j = 0; j < h.entries; j++) {
            if (field.entries[j].model != i) continue;
            referenced = true;
            if ((count == 0) != (field.entries[j].page != 0)) goto failed;
        }
        if (!referenced) goto failed;
        if (count) {
            if (slot >= FieldTiles) goto failed;
            uint32_t tile[FieldTileBytes/4], palette[TexturePaletteBytes/4];
            if (!fread(tile,sizeof tile,1,file) || !fread(palette,sizeof palette,1,file) ||
                !uploadFieldTile(slot,tile,palette)) goto failed;
            m->corners = malloc(count*sizeof(Corner));
            if (!m->corners) goto failed;
            m->count = count;
        }
        if (!readModel(file,&m->model,m->corners,count,FieldItemOffset+slot*FieldTileBytes,
                       ActorFirstPalette+slot)) goto failed;
        if (count) slot++;
    }
    if (fgetc(file) != EOF || ferror(file)) goto failed;
    field.count = h.entries;
    field.state = state;
    return true;
failed:
    pickupUnloadField();
    return false;
}

bool pickupPreviewMap(FILE *(*open)(const char *))
{
    if (phase != Preparing || activeItem != FieldPickup) return true;
    unsigned page = field.entries[field.selected].page;
    if (!page) return true;
    FILE *file = open("papermap");
    if (!file) return false;
    MapLayout layout;
    field.preview = malloc(sizeof *field.preview);
    bool ok = field.preview && mapLayoutRead(file,&layout) &&
              mapReadSheet(file,&layout.pages[page],field.state,field.preview);
    fclose(file);
    if (!ok) pickupCancel();
    return ok;
}

static void drawMapPreview(uint16_t *pixels)
{
    // MapEvent_MapItemTake applies 11/32 brightness. Reserve the first four
    // palette rows for text and the two choices.
    const MapArt *art = field.preview;
    for (unsigned i = 0; i < MapColors; i++) {
        unsigned color = art->palette[i];
        BG_PALETTE[64+i] = RGB15((color&31)*11/32,((color>>5)&31)*11/32,((color>>10)&31)*11/32);
    }
    for (unsigned y = 0; y < 192; y++) {
        const uint8_t *row = art->pixels[(2*y+1)*MapRows/(2*192)];
        for (unsigned x = 0; x < 256; x += 2) {
            unsigned left = row[(2*x+1)*MapColumns/512], right = row[(2*x+3)*MapColumns/512];
            *pixels++ = (64+left) | ((64+right)<<8);
        }
    }
}

bool pickupFieldVisible(unsigned slot)
{
    return slot < field.count && !gameEvent(field.state,field.entries[slot].flag) &&
           !(phase == Inspecting && activeItem == FieldPickup && slot == field.selected);
}

bool pickupLoadChurchItems(FILE *file)
{
    char magic[4];
    uint16_t palettes[ChurchItemCount][16], tiles[ChurchItemCount][ChurchItemTileBytes/2];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHCI", 4) ||
        fread(tiles, sizeof tiles, 1, file) != 1 ||
        fread(palettes, sizeof palettes, 1, file) != 1 ||
        !pickupLoad(file, Flauros, TextureBankBytes+ChurchItemOffset, ChurchFirstItemPalette) ||
        !pickupLoad(file, DrawbridgeKey, TextureBankBytes+ChurchItemOffset+ChurchItemTileBytes, ChurchFirstItemPalette+1) ||
        fgetc(file) != EOF || ferror(file)) return false;
    return uploadTextureBankD(ChurchItemOffset, tiles, sizeof tiles,
                              ChurchFirstItemPalette, palettes, sizeof palettes);
}

static bool loadMessage(FILE *file, Glyph *glyphs, unsigned capacity,
                        uint16_t *glyphCount, uint16_t *messageLength)
{
    uint16_t count, length;
    if (fread(&count, 2, 1, file) != 1 || !count || count > capacity ||
        fread(&length, 2, 1, file) != 1 || !length || length > count ||
        !readPrompt(file, glyphs, count))
        return false;
    *glyphCount = count;
    *messageLength = length;
    return true;
}

static bool loadNotice(FILE *file, Glyph *glyphs, unsigned capacity, uint16_t *glyphCount)
{
    uint16_t count, length;
    if (!loadMessage(file, glyphs, capacity, &count, &length) || count != length) return false;
    *glyphCount = count;
    return true;
}

bool boilerLoad(FILE *file)
{
    return loadMessage(file, boilerQuestion, 48, &boilerCount, &boilerLength) && boilerLength < boilerCount &&
           loadNotice(file, boilerNoEffect, 24, &boilerNoEffectCount) &&
           loadNotice(file, boilerRunning, 24, &boilerRunningCount);
}

void boilerStart(void)
{
    if (!boilerCount || pickupActive()) return;
    ticks = selected = flash = shown = 0;
    phase = BoilerStopping;
}

bool boilerPowered(void) { return activeGame.flags & BoilerPowered; }

bool boilerGlow(void)
{
    if (boilerPowered()) return true;
    return phase == BoilerStarting && (towerFlags() & MoonPlaced) &&
           ticks >= BoilerBlinkAge && (ticks-BoilerBlinkAge)%51 < 27;
}

unsigned boilerVolume(void)
{
    if (arenaCleared()) return 0;
    if (roomCurrent() == BasementStair) return boilerPowered() ? 25 : 0;
    if (roomCurrent() != BoilerRoom || !(towerFlags() & MoonPlaced)) return 0;
    if (phase == BoilerStarting) {
        unsigned volume = 12 + ticks*8/25;
        return volume < 127 ? volume : 127;
    }
    return boilerPowered() ? 127 : 12;
}

bool towerDoorLoad(FILE *file) { return loadNotice(file, towerDoorGlyphs, 24, &towerDoorCount); }

void towerDoorStart(void)
{
    if (!towerDoorCount || pickupActive()) return;
    shown = 0;
    phase = TowerInsideNotice;
}

bool lobbyFanLoad(FILE *file)
{
    return loadNotice(file, fanGlyphs[0], 48, &fanCount[0]) &&
           loadNotice(file, fanGlyphs[1], 48, &fanCount[1]);
}

void lobbyFanStart(void)
{
    if (!fanCount[0] || pickupActive()) return;
    fanPage = shown = 0;
    phase = LobbyFanNotice;
}

bool latchLoad(FILE *file) { return loadNotice(file, latchGlyphs, 24, &latchCount); }

bool westLatchLoad(FILE *file)
{
    return loadNotice(file, westDoorGlyphs[0], 24, &westDoorCount[0]) &&
           loadNotice(file, westDoorGlyphs[1], 24, &westDoorCount[1]);
}

bool westLatchStart(bool unlock)
{
    if (westLatchUnlocked() || !westDoorCount[unlock] || pickupActive()) return false;
    phase = unlock ? WestLatchNotice : WestLockedNotice;
    ticks = shown = 0;
    return true;
}

bool westLatchUnlocked(void) { return gameEvent(&activeGame, WestHallUnlatched); }

static bool loadDoorMessage(FILE *file, DoorMessage message)
{
    return loadNotice(file, schoolDoorGlyphs[message], 48, &schoolDoorCount[message]);
}

bool schoolDoorLoad(FILE *file, bool classroom)
{
    if (!loadDoorMessage(file, DoorLockedMessage)) return false;
    if (classroom)
        return loadDoorMessage(file, DoorUnlatchedMessage) && loadDoorMessage(file, ClassroomKeyMessage);
    return loadDoorMessage(file, LibraryKeyMessage);
}

bool gordonDoorLoad(FILE *file)
{
    return loadDoorMessage(file, GordonKeyMessage) && loadDoorMessage(file, SchoolFinishedMessage);
}

bool jammedDoorMessageLoad(FILE *file) { return loadDoorMessage(file, DoorJammedMessage); }

static ItemId doorKey(DoorMessage message)
{
    switch (message) {
    case LibraryKeyMessage: return ItemLibraryReserveKey;
    case ClassroomKeyMessage: return ItemClassroomKey;
    case GordonKeyMessage: return ItemGordonKey;
    default: return ItemNone;
    }
}

bool schoolDoorStart(DoorMessage message, unsigned flag)
{
    if ((unsigned)message >= DoorMessageCount || (flag & ~SchoolDoorFlags) ||
        !schoolDoorCount[message] || pickupActive()) return false;
    ItemId key = doorKey(message);
    if (key != ItemNone && !inventoryAmount(key)) return false;
    doorMessage = message;
    pendingDoorFlag = flag;
    phase = SchoolDoorNotice;
    ticks = shown = 0;
    return true;
}

unsigned schoolDoorFlags(void) { return activeGame.schoolFlags & SchoolDoorFlags; }

bool pickupLoadEmptyShelf(FILE *file) { return loadNotice(file, emptyShelfGlyphs, 24, &emptyShelfCount); }

bool pickupLoadEmptyHand(FILE *file) { return loadNotice(file, emptyHandGlyphs, 48, &emptyHandCount); }

bool pickupLoadScatteredCards(FILE *file)
{
    return loadNotice(file, scatteredCardsGlyphs, 24, &scatteredCardsCount);
}

bool latchStart(void)
{
    if (latchUnlocked() || !latchCount || pickupActive()) return false;
    phase = LatchNotice;
    ticks = shown = 0;
    return true;
}

bool latchUnlocked(void) { return activeGame.flags & LatchOpen; }

bool pickupGordonKeyTaken(void) { return activeGame.campaignFlags & GordonKeyTaken; }

bool pickupActive(void)
{
    return phase != Inactive;
}

void pickupCancel(void)
{
    free(field.preview);
    field.preview = NULL;
    phase = Inactive;
}

static bool kneelingKey(PickupItem item)
{
    return item == ClassroomKey || item == LibraryReserveKey || item == GordonKey;
}

static bool kneelingPickup(PickupItem item)
{
    return item == SilverMedallion || item == RestroomShotgun || kneelingKey(item);
}

static void preparePickup(PickupItem item)
{
    activeItem = item;
    ticks = selected = flash = shown = 0;
    phase = kneelingPickup(item) ? Stopping : Preparing;
}

void pickupStart(void)
{
    if (pickupActive()) return;
    for (unsigned i = 0; i < field.count; i++) {
        const FieldEntry *entry = field.entries+i;
        if (!pickupFieldVisible(i) || (entry->required && !gameEvent(field.state,entry->required)) ||
            !playerFacingPoint(entry->x,entry->z)) continue;
        field.selected = i;
        preparePickup(FieldPickup);
        return;
    }
    if (roomCurrent() == EquipmentRoom) {
        if (!models[Chemical].loaded || !playerFacingChemical()) return;
        if (activeGame.flags & ChemicalTaken) {
            phase = EmptyShelfNotice;
            ticks = shown = 0;
        } else {
            preparePickup(Chemical);
        }
        return;
    }
    if (roomCurrent() == ChemistryLab) {
        if (!statueOpened() || !fieldEventFacingHand()) return;
        if (activeGame.flags & GoldHeld) {
            phase = EmptyHandNotice;
            ticks = shown = 0;
        } else {
            preparePickup(GoldMedallion);
        }
        return;
    }
    if (roomCurrent() == OtherworldStorage) {
        if (models[RubberBall].loaded && !pickupHidden(RubberBall) && playerFacingRubberBall())
            preparePickup(RubberBall);
        return;
    }
    if (roomCurrent() == NorthClassroom) {
        if (models[PictureCard].loaded && !pickupHidden(PictureCard) && playerFacingCard())
            preparePickup(PictureCard);
        else if (scatteredCardsCount && playerFacingScatteredCards()) {
            phase = ScatteredCardsNotice;
            shown = 0;
        }
        return;
    }
    if (roomCurrent() == BalkanChurch) {
        if (!playerFacingChurchItems()) return;
        for (PickupItem item = Flauros; item <= DrawbridgeKey; item++) {
            if (!models[item].loaded || pickupHidden(item)) continue;
            preparePickup(item);
            break;
        }
        return;
    }
    PickupItem first, last;
    if (roomCurrent() == MusicRoom) {
        first = last = SilverMedallion;
    } else if (roomCurrent() == Infirmary) {
        first = HealthDrink;
        last = FirstAidKit;
    } else if (roomCurrent() == OtherworldLobby) {
        first = LobbyKit;
        last = LobbyBullets;
    } else if (roomCurrent() == OtherworldCourtyard) {
        first = last = ClassroomKey;
    } else if (roomCurrent() == OtherworldLockerRoom) {
        first = last = LibraryReserveKey;
    } else if (roomCurrent() == OtherworldBasementStorage) {
        first = BasementAmpoule;
        last = BasementSpareShells;
    } else if (roomCurrent() == OtherworldMensRestroom && shotgunStallOpened()) {
        first = last = RestroomShotgun;
    } else if (roomCurrent() == BoilerRoom) {
        first = last = GordonKey;
    } else {
        return;
    }
    // Check the props in their original event scan order.
    for (PickupItem item = first; item <= last; item++) {
        if (!pickupModel(item)->loaded || pickupHidden(item) ||
            !playerFacingPoint(pickups[item].x, pickups[item].z)) continue;
        preparePickup(item);
        break;
    }
}

PlayerAction pickupAction(void)
{
    if (activeItem == RestroomShotgun) {
        if (phase == Kneeling || phase == Inspecting) return PlayerShotgunReach;
        if (phase == Rising) return PlayerShotgunRise;
    }
    if (kneelingPickup(activeItem) && (phase == Kneeling || phase == Inspecting))
        return kneelingKey(activeItem) ? PlayerDrainKneel : PlayerKneel;
    if (phase == Rising)
        return kneelingKey(activeItem) ? PlayerDrainRise : PlayerRise;
    return PlayerMove;
}

bool pickupHidden(PickupItem item)
{
    if ((unsigned)item >= FieldPickup) return true;
    if (phase == Inspecting && activeItem == item) return true;
    if (item == ClassroomKey)
        return !(roofDrainFlags() & RoofKeyFlushed) || (roofDrainFlags() & ClassroomKeyTaken);
    if (item == LibraryReserveKey)
        return !(lockerFlags() & LockerBodyFell) || (lockerFlags() & LibraryReserveKeyTaken);
    if (item == GordonKey)
        return !arenaCleared() || pickupGordonKeyTaken();
    if (item == Flauros || item == DrawbridgeKey)
        return (activeGame.schoolFlags & pickups[item].flag) ||
               (item == Flauros && dahliaActive() && !dahliaFlaurosPlaced());
    if (item >= BasementAmpoule) return (activeGame.schoolFlags & pickups[item].flag) != 0;
    return (activeGame.flags & pickups[item].flag) != 0;
}

PickupSound pickupTick(unsigned pressed)
{
    bool silver = activeItem == SilverMedallion;
    const Model *m = pickupModel(activeItem);
    const unsigned promptDelay = silver ? 16 : 21;
    switch (phase) {
    case LobbyFanNotice:
        if (shown < fanCount[fanPage])
            shown = (pressed & (KEY_A | KEY_B)) ? fanCount[fanPage] : shown+1;
        else if (pressed & (KEY_A | KEY_B)) {
            shown = 0;
            if (fanPage == 0) fanPage = 1;
            else phase = Inactive;
        }
        break;
    case LatchNotice:
    case WestLatchNotice:
    case WestLockedNotice:
    case SchoolDoorNotice:
    case EmptyShelfNotice:
    case EmptyHandNotice:
    case BoilerNoEffect:
    case BoilerRunning:
    case ScatteredCardsNotice:
    case TowerInsideNotice: {
        // Event_DisplayMapMsgWithSfx delays the first latch glyph by 0.2 s.
        bool latch = phase == LatchNotice;
        bool westDoor = phase == WestLatchNotice || phase == WestLockedNotice;
        bool schoolDoor = phase == SchoolDoorNotice;
        unsigned count = schoolDoor ? schoolDoorCount[doorMessage] :
                         westDoor ? westDoorCount[phase == WestLatchNotice] :
                         latch ? latchCount : phase == EmptyHandNotice ? emptyHandCount :
                         phase == BoilerNoEffect ? boilerNoEffectCount :
                         phase == BoilerRunning ? boilerRunningCount :
                         phase == TowerInsideNotice ? towerDoorCount :
                         phase == ScatteredCardsNotice ? scatteredCardsCount : emptyShelfCount;
        bool advance = pressed & (KEY_A | KEY_B);
        if ((latch || westDoor || schoolDoor) && ++ticks < 12) break;
        if (shown < count) {
            shown = advance ? count : shown+1;
        } else if (advance) {
            if (latch) activeGame.flags |= LatchOpen;
            if (phase == WestLatchNotice) gameSetEvent(&activeGame, WestHallUnlatched, true);
            if (schoolDoor) {
                inventoryRemove(doorKey(doorMessage), 1);
                if (doorMessage == LibraryKeyMessage) lockerSetFlags(LibraryReserveUnlocked);
                activeGame.schoolFlags |= pendingDoorFlag;
            }
            phase = Inactive;
        }
        break;
    }
    case BoilerStopping:
        if (playerStopped()) phase = boilerPowered() ? BoilerRunning : BoilerPrompt;
        break;
    case BoilerPrompt:
        if (shown < boilerCount) {
            shown = pressed & (KEY_A | KEY_B) ? boilerCount : shown+1;
            if (shown >= boilerLength) shown = boilerCount;
            break;
        }
        flash++;
        if ((pressed & KEY_A) && !(pressed & KEY_B) && !selected) {
            phase = BoilerStarting;
            ticks = shown = 0;
            return PickupBoilerSwitch;
        }
        if (pressed & (KEY_A | KEY_B)) {
            phase = Inactive;
            return PickupCancel;
        }
        if ((pressed & KEY_UP && selected) || (pressed & KEY_DOWN && !selected)) {
            selected = !selected;
            flash = 0;
            return PickupMove;
        }
        break;
    case BoilerStarting:
        ticks++;
        if (!(towerFlags() & MoonPlaced)) {
            if (ticks >= 31) phase = BoilerNoEffect;
        } else {
            if (ticks == BoilerStartAge) return PickupBoilerStart;
            if (ticks == BoilerPowerAge) activeGame.flags |= BoilerPowered;
            if (ticks >= BoilerFinishAge) phase = Inactive;
        }
        break;
    case Stopping:
        if (playerStopped()) phase = Kneeling;
        break;
    case Kneeling:
        if (playerActionDone(pickupAction())) {
            ticks = selected = flash = shown = 0;
            phase = Inspecting;
        }
        break;
    case Preparing: {
        // The PS1 loads the item model with player control frozen.
        unsigned delay = activeItem == HealthDrink ? 23 : activeItem == GoldMedallion ? 32 : 27;
        if (++ticks >= delay) {
            ticks = 0;
            phase = Inspecting;
        }
        break;
    }
    case Inspecting:
        ticks++;
        if (ticks < promptDelay) break;
        if (shown < m->glyphCount) {
            shown = (pressed & (KEY_A|KEY_B)) ? m->glyphCount : ticks-promptDelay;
            if (shown >= m->messageLength) shown = m->glyphCount;
        } else {
            flash++;
            unsigned previous = selected;
            if (pressed & KEY_UP) selected = 0;
            if (pressed & KEY_DOWN) selected = 1;
            if (previous != selected) flash = 0;
            if (pressed & (KEY_A|KEY_B)) {
                bool accept = (pressed & KEY_A) && !selected && !(pressed & KEY_B);
                const FieldEntry *entry = activeItem == FieldPickup ? field.entries+field.selected : NULL;
                ItemStack reward = entry ? entry->reward : rewards[activeItem];
                if (accept && !(entry && entry->page))
                    accept = inventoryCollect(reward, optionsCurrent()->bulletMultiplier,
                                              gameDifficulty() == DifficultyEasy);
                if (accept) {
                    if (entry) {
                        fieldEventCollect(field.state,entry->flag);
                        if (entry->page) mapCollect(field.state,entry->page);
                        if (reward.id == ItemPocketRadio) radioSetEnabled(true);
                    } else if (activeItem == ClassroomKey) roofDrainSetFlags(ClassroomKeyTaken);
                    else if (activeItem == LibraryReserveKey) lockerSetFlags(LibraryReserveKeyTaken);
                    else if (activeItem == GordonKey) activeGame.campaignFlags |= GordonKeyTaken;
                    else if (activeItem >= BasementAmpoule) activeGame.schoolFlags |= pickups[activeItem].flag;
                    else activeGame.flags |= pickups[activeItem].flag;
                    ItemId item = reward.id;
                    if (inventoryItemKind(item) == ItemWeapon) weaponCollect(item);
                }
                if (kneelingPickup(activeItem)) phase = Rising;
                else pickupCancel();
                return accept ? PickupConfirm : PickupCancel;
            }
            if (previous != selected) return PickupMove;
        }
        break;
    case Rising:
        if (playerActionDone(pickupAction())) phase = Inactive;
        break;
    default:
        break;
    }
    return PickupQuiet;
}

void pickupDrawItem(void)
{
    bool silver = activeItem == SilverMedallion;
    bool chemical = activeItem == Chemical;
    bool altarItem = activeItem == Flauros || activeItem == DrawbridgeKey;
    if (phase != Inspecting || ticks < (silver ? 4u : 3u)) return;
    const FieldModel *extra = activeItem == FieldPickup ? field.models+field.entries[field.selected].model : NULL;
    if (extra && !extra->count) return;
    const Model *m = pickupModel(activeItem);
    // The field and pickup share the W buffer. Keep the inspection view
    // in front of the field's near plane even with a close follow camera.
    // Scale the frustum and model together to preserve the PS1 framing.
    const int divisor = 16;
    int depth = 1872*4/divisor, near = 1450*4/divisor;
    glViewport(0, 0, 255, 191);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustumf32(-160*near/224, 160*near/224, -120*near/224, 120*near/224, near, 64*4096/divisor);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef32(0, -64*4/divisor, -depth);
    glLight(0, RGB15(31,31,31), 0, 0, -511);
    glMaterialf(GL_AMBIENT, RGB15(16,16,16));
    glMaterialf(GL_DIFFUSE, RGB15(26,26,26));
    unsigned age = ticks & ~1u;
    unsigned expanded = silver ? 18 : 21;
    unsigned angle = age > expanded ? ((age-expanded)%120)*32768u/120 : 0;
    glRotateYi(-(int)(angle & 32767));
    glRotateXi(chemical ? -4096 : 4096);
    int scale = 4096;
    if (age < expanded)
        scale = silver ? (int)(age-2)*4096/15 : (int)age*4096/(chemical ? 21 : 15);
    if (scale > 4096) scale = 4096;
    glScalef32(scale/divisor, scale/divisor, scale/divisor);
    unsigned height = silver || chemical || activeItem == GoldMedallion || activeItem == PictureCard ||
                      activeItem == ClassroomKey || activeItem == LibraryReserveKey || activeItem == RestroomShotgun ||
                      altarItem || extra ? TEXTURE_SIZE_64 :
                      activeItem == LobbyKit || activeItem == LobbyBullets ? TEXTURE_SIZE_128 : TEXTURE_SIZE_256;
    unsigned cutout = activeItem == ClassroomKey ? GL_TEXTURE_COLOR0_TRANSPARENT : 0;
    GFX_TEX_FORMAT = m->textureAddress | (TEXTURE_SIZE_64 << 20) | (height << 23) |
                     (GL_RGB16 << 26) | cutout;
    GFX_PAL_FORMAT = m->paletteAddress;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | POLY_FORMAT_LIGHT0);
    glBegin(GL_TRIANGLES);
    unsigned count = extra ? extra->count : pickups[activeItem].cornerCount;
    const Corner *corners = extra ? extra->corners : pickups[activeItem].corners;
    for (unsigned i = 0; i < count; i++) {
        const Corner *c = corners+i;
        glNormal(c->normal);
        glTexCoord2t16(c->u << 4, c->v << 4);
        glVertex3v16(c->x*4, c->y*4, c->z*4);
    }
    glEnd();
}

void pickupDrawPrompt(int bg)
{
    static unsigned lastShown, lastHighlight;
    unsigned visible = phase >= LatchNotice || phase == Inspecting ? shown : 0;
    const Glyph *text = phase == LatchNotice ? latchGlyphs :
                        phase == WestLatchNotice ? westDoorGlyphs[1] :
                        phase == WestLockedNotice ? westDoorGlyphs[0] :
                        phase == SchoolDoorNotice ? schoolDoorGlyphs[doorMessage] :
                        phase == EmptyShelfNotice ? emptyShelfGlyphs :
                        phase == EmptyHandNotice ? emptyHandGlyphs : phase == BoilerPrompt ? boilerQuestion :
                        phase == BoilerNoEffect ? boilerNoEffect :
                        phase == BoilerRunning ? boilerRunning :
                        phase == TowerInsideNotice ? towerDoorGlyphs :
                        phase == LobbyFanNotice ? fanGlyphs[fanPage] :
                        phase == ScatteredCardsNotice ? scatteredCardsGlyphs : pickupModel(activeItem)->glyphs;
    if (!visible) {
        bgHide(bg);
        lastShown = 0;
        return;
    }
    uint16_t *pixels = bgGetGfxPtr(bg);
    if (!lastShown) {
        if (field.preview) drawMapPreview(pixels);
        else dmaFillHalfWords(0, pixels, 256*192);
    }
    if (visible > lastShown) glyphsDraw(pixels, text+lastShown, visible-lastShown);
    unsigned highlight = (flash/15)%2 == 0 ? selected : 2;
    if (!lastShown || lastHighlight != highlight) {
        for (unsigned i = 1; i < 16; i++) {
            uint16_t white = fontPalette[i] & 0x7fff;
            unsigned level = white & 31;
            BG_PALETTE[i] = white;
            BG_PALETTE[16+i] = RGB15(level*24/128, level, level*40/128);
            for (unsigned j = 0; j < 2; j++)
                BG_PALETTE[32+j*16+i] = highlight == j ? RGB15(level,0,0) : white;
        }
        lastHighlight = highlight;
    }
    lastShown = visible;
    bgShow(bg);
}
