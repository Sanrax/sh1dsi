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
#include "pickup.h"
#include "field_event.h"
#include "glyph.h"
#include "statue.h"
#include "shotgun_stall.h"
#include "weapon.h"
#include "options.h"
#include "map_trigger.h"
#include "room_contract.h"

_Static_assert((int)FieldTiles == PickupTileLimit, "pickup VRAM slots");
_Static_assert(GameEventWords*32 == EventFlagLimit, "event flag capacity");

typedef struct {
    int16_t x, y, z;
    uint8_t u, v;
    uint32_t normal;
} Corner;

typedef struct {
    unsigned height;
    Glyph glyphs[64];
    uint16_t glyphCount, messageLength;
    unsigned textureAddress, paletteAddress;
} Model;

static uint16_t fontPalette[16];
static enum { Inactive, Stopping, Kneeling, Preparing, Inspecting, Rising, LatchNotice,
              EmptyShelfNotice, EmptyHandNotice, BoilerStopping, BoilerPrompt,
              BoilerStarting, BoilerNoEffect, BoilerRunning, TowerInsideNotice, LobbyFanNotice, ScatteredCardsNotice,
              WestLatchNotice, WestLockedNotice, SchoolDoorNotice } phase;
static unsigned activeFlag;
static unsigned ticks, selected, flash, shown;

enum { TakeStanding, TakeKneel, TakeFloor, TakeShotgun };
typedef struct {
    uint16_t required, flag;
    ItemStack reward;
    uint8_t page, model, row, motion, count, event;
    MapPoint points[PickupPointLimit];
} FieldEntry;
_Static_assert(sizeof(FieldEntry) == 12+12*PickupPointLimit, "field pickup record");

typedef struct {
    Model model;
    unsigned count;
    Corner *corners;
} FieldModel;

static struct {
    GameState *state;
    FieldEntry entries[RoomPickupLimit];
    FieldModel *models;
    MapArt *preview;
    unsigned count, modelCount, selected;
} field;

static FieldModel *selectedModel(void)
{
    return &field.models[field.entries[field.selected].model];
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
    m->textureAddress = textureOffset >> 3;
    m->paletteAddress = palette * 2;
    return true;
}

void pickupUnloadField(void)
{
    if (activeFlag) pickupCancel();
    for (unsigned i = 0; i < field.modelCount; i++) free(field.models[i].corners);
    free(field.models);
    memset(&field, 0, sizeof field);
}

typedef struct {
    unsigned offset, bytes, palette, rows, stride;
} PickupAtlas;

static bool loadBank(FILE *file, GameState *state, const PickupAtlas *atlas)
{
    struct { char magic[4]; uint16_t entries, models; } h;
    pickupUnloadField();
    if (!file || !state || !fread(&h,sizeof h,1,file) || memcmp(h.magic,"SHP5",4) ||
        !h.entries || h.entries > sizeof field.entries/sizeof *field.entries ||
        !h.models || h.models > h.entries ||
        fread(field.entries,sizeof(FieldEntry),h.entries,file) != h.entries) return false;
    bool floorMotion = false;
    for (unsigned i = 0; i < h.entries; i++) {
        const FieldEntry *entry = &field.entries[i];
        if (!entry->flag || entry->flag >= GameEventWords*32 || entry->required >= GameEventWords*32 ||
            entry->flag == entry->required || !entry->count || entry->count > PickupPointLimit ||
            entry->model >= h.models || (atlas ? entry->row >= atlas->rows : entry->row != 0) ||
            (i && entry->event <= field.entries[i-1].event) || entry->motion > TakeShotgun ||
            (!atlas && entry->motion != TakeStanding && entry->motion != TakeFloor) ||
            (entry->page ? entry->page >= PaperLimit || entry->reward.id || entry->reward.count != 1 :
                           !inventoryStackValid(entry->reward.id, entry->reward.count))) return false;
        for (unsigned j = 0; j < entry->count; j++) {
            const MapPoint *p = &entry->points[j];
            if (!roomPointValid(p->x, p->z) || p->y || (!p->b && p->a)) return false;
        }
        floorMotion |= entry->motion == TakeFloor;
        for (unsigned j = 0; j < i; j++)
            if (field.entries[j].flag == entry->flag) return false;
    }
    // Embedded room banks already loaded their clips with the model atlas.
    if (floorMotion && !atlas && !playerLoadDrainAnimation(file)) return false;
    field.models = calloc(h.models,sizeof(FieldModel));
    if (!field.models) return false;
    field.modelCount = h.models;
    unsigned slot = 0;
    for (unsigned i = 0; i < h.models; i++) {
        FieldModel *m = field.models+i;
        uint16_t count;
        if (!fread(&count,sizeof count,1,file) || count > PickupCornerLimit || count%3) goto failed;
        const FieldEntry *owner = NULL;
        for (unsigned j = 0; j < h.entries; j++) {
            const FieldEntry *entry = field.entries+j;
            if (entry->model != i) continue;
            if ((count == 0) != (entry->page != 0) || (owner && owner->row != entry->row)) goto failed;
            owner = entry;
        }
        if (!owner) goto failed;
        unsigned texture = 0, palette = 0, height = TEXTURE_SIZE_64;
        if (count) {
            if (atlas) {
                texture = atlas->offset+i*atlas->stride;
                palette = atlas->palette+owner->row;
                if (atlas->stride && i >= atlas->bytes/atlas->stride) goto failed;
                if (!atlas->stride)
                    height = atlas->bytes == 8192 ? TEXTURE_SIZE_256 :
                             atlas->bytes == 4096 ? TEXTURE_SIZE_128 : TEXTURE_SIZE_64;
            } else {
                if (slot >= FieldTiles) goto failed;
                uint32_t tile[FieldTileBytes/4], colors[TexturePaletteBytes/4];
                if (!fread(tile,sizeof tile,1,file) || !fread(colors,sizeof colors,1,file) ||
                    !uploadFieldTile(slot,tile,colors)) goto failed;
                texture = FieldItemOffset+slot*FieldTileBytes;
                palette = ActorFirstPalette+slot++;
            }
            m->corners = malloc(count*sizeof(Corner));
            if (!m->corners) goto failed;
            m->count = count;
        }
        m->model.height = height;
        if (!readModel(file,&m->model,m->corners,count,texture,palette)) goto failed;
    }
    if ((!atlas && fgetc(file) != EOF) || ferror(file)) goto failed;
    field.count = h.entries;
    field.state = state;
    return true;
failed:
    pickupUnloadField();
    return false;
}

bool pickupLoadField(FILE *file, GameState *state)
{
    return loadBank(file, state, NULL);
}

bool pickupLoadAtlas(FILE *file, unsigned texture, unsigned bytes, unsigned palette, unsigned rows)
{
    PickupAtlas atlas = {texture, bytes, palette, rows, 0};
    return loadBank(file, &activeGame, &atlas);
}

bool pickupPreviewMap(FILE *(*open)(const char *))
{
    if (phase != Preparing) return true;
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
    return slot < field.count && !pickupHidden(field.entries[slot].flag);
}

bool pickupLoadChurchItems(FILE *file)
{
    char magic[4];
    uint16_t palettes[ChurchItemCount][16], tiles[ChurchItemCount][ChurchItemTileBytes/2];
    PickupAtlas atlas = {TextureBankBytes+ChurchItemOffset, sizeof tiles, ChurchFirstItemPalette,
                         ChurchItemCount, ChurchItemTileBytes};
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHC2", 4) ||
        fread(tiles, sizeof tiles, 1, file) != 1 ||
        fread(palettes, sizeof palettes, 1, file) != 1 ||
        !loadBank(file, &activeGame, &atlas) || fgetc(file) != EOF || ferror(file)) return false;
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

bool pickupGordonKeyTaken(void) { return gameEvent(&activeGame, GordonKeyTaken); }

bool pickupActive(void)
{
    return phase != Inactive;
}

static void finishPickup(bool accepted)
{
    if (!accepted && phase == Inspecting && (field.entries[field.selected].motion == TakeFloor ||
                                             activeFlag == LionTaken || activeFlag == ScarecrowTaken))
        gameSetEvent(field.state, activeFlag, false);
    free(field.preview);
    field.preview = NULL;
    phase = Inactive;
    activeFlag = 0;
}

void pickupCancel(void) { finishPickup(false); }

static unsigned pickupMotion(void)
{
    return activeFlag ? field.entries[field.selected].motion : TakeStanding;
}

// The corresponding puzzles still store their completion in the original
// port's compact state fields. MAP_EVENTS supplies the USA prerequisite ID.
static bool satisfied(unsigned required)
{
    switch (required) {
    case 0: return true;
    case 74: return statueOpened();
    case 75: return (field.state->flags & PianoSolved) != 0;
    case 96: return shotgunStallOpened();
    case 106: return (lockerFlags() & LockerBodyFell) != 0;
    case 113: return (roofDrainFlags() & RoofKeyFlushed) != 0;
    default: return gameEvent(field.state, required);
    }
}

static bool facing(const FieldEntry *entry)
{
    for (unsigned i = 0; i < entry->count; i++) {
        const MapPoint *p = &entry->points[i];
        if (p->b ? mapTriggerFacing(field.state, p) : playerFacingPoint(p->x, p->z)) return true;
    }
    return false;
}

// USA Event_Update chooses the first eligible MAP_EVENTS record. A
// TouchFacing supply can lie inside a larger TouchObbFacing notice.
bool pickupPrecedes(unsigned event)
{
    for (unsigned i = 0; i < field.count && field.entries[i].event < event; i++) {
        const FieldEntry *entry = field.entries+i;
        if (satisfied(entry->required) && !pickupHidden(entry->flag) && facing(entry)) return true;
    }
    return false;
}

void pickupStart(void)
{
    if (pickupActive()) return;
    for (unsigned i = 0; i < field.count; i++) {
        const FieldEntry *entry = field.entries+i;
        if (!satisfied(entry->required) || !facing(entry)) continue;
        if (pickupHidden(entry->flag)) {
            if (entry->flag == ChemicalTaken) phase = EmptyShelfNotice;
            else if (entry->flag == GoldHeld) phase = EmptyHandNotice;
            else continue;
        } else {
            field.selected = i;
            activeFlag = entry->flag;
            phase = pickupMotion() != TakeStanding ? Stopping : Preparing;
        }
        ticks = selected = flash = shown = 0;
        return;
    }
    if (roomCurrent() == NorthClassroom && scatteredCardsCount && playerFacingScatteredCards()) {
        phase = ScatteredCardsNotice;
        shown = 0;
    }
}

PlayerAction pickupAction(void)
{
    if (pickupMotion() == TakeShotgun) {
        if (phase == Kneeling || phase == Inspecting) return PlayerShotgunReach;
        if (phase == Rising) return PlayerShotgunRise;
    }
    if (pickupMotion() != TakeStanding && (phase == Kneeling || phase == Inspecting))
        return pickupMotion() == TakeFloor ? PlayerDrainKneel : PlayerKneel;
    if (phase == Rising)
        return pickupMotion() == TakeFloor ? PlayerDrainRise : PlayerRise;
    return PlayerMove;
}

bool pickupHidden(unsigned flag)
{
    if (!flag || flag >= GameEventWords*32 || (phase == Inspecting && activeFlag == flag)) return true;
    if (gameEvent(&activeGame, flag)) return true;
    if (flag == ClassroomKeyTaken) return !(roofDrainFlags() & RoofKeyFlushed);
    if (flag == LibraryReserveKeyTaken) return !(lockerFlags() & LockerBodyFell);
    if (flag == GordonKeyTaken) return !arenaCleared();
    // MAP2_S01 Map_WorldObjectsUpdate gates the altar model on event 176.
    return flag == FlaurosTaken && !gameEvent(&activeGame, FlaurosPlaced);
}

PickupSound pickupTick(unsigned pressed)
{
    bool silver = activeFlag == SilverHeld;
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
                gameSetSchoolFlags(&activeGame, pendingDoorFlag);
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
            // MAP2_S00 SteelPipeTake and the three school key callbacks
            // raise the event while displaying the model, before the choice.
            if (pickupMotion() == TakeFloor) gameSetEvent(field.state, activeFlag, true);
            ticks = selected = flash = shown = 0;
            phase = Inspecting;
        }
        break;
    case Preparing: {
        // The PS1 loads the item model with player control frozen.
        // USA MAP2_S00 Event_ItemTake raises the flag 23 VBlanks after
        // dispatch for both standing keys. A decline keeps the map edit.
        bool key = activeFlag == LionTaken || activeFlag == ScarecrowTaken;
        unsigned delay = key || activeFlag == DrinkHeld ? 23 : activeFlag == GoldHeld ? 32 : 27;
        if (++ticks >= delay) {
            if (key) fieldEventCollect(field.state, activeFlag);
            ticks = 0;
            phase = Inspecting;
        }
        break;
    }
    case Inspecting: {
        const Model *m = &selectedModel()->model;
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
                const FieldEntry *entry = field.entries+field.selected;
                ItemStack reward = entry->reward;
                if (accept && !entry->page)
                    accept = inventoryCollect(reward, optionsCurrent()->bulletMultiplier,
                                              gameDifficulty() == DifficultyEasy);
                if (accept) {
                    fieldEventCollect(field.state,entry->flag);
                    if (entry->page) mapCollect(field.state,entry->page);
                    if (reward.id == ItemPocketRadio) radioSetEnabled(true);
                    ItemId item = reward.id;
                    if (inventoryItemKind(item) == ItemWeapon) weaponCollect(item);
                }
                if (!accept && pickupMotion() == TakeFloor) gameSetEvent(field.state, activeFlag, false);
                if (pickupMotion() != TakeStanding) phase = Rising;
                else finishPickup(accept);
                return accept ? PickupConfirm : PickupCancel;
            }
            if (previous != selected) return PickupMove;
        }
        break;
    }
    case Rising:
        if (playerActionDone(pickupAction())) pickupCancel();
        break;
    default:
        break;
    }
    return PickupQuiet;
}

void pickupDrawItem(void)
{
    bool silver = activeFlag == SilverHeld;
    bool chemical = activeFlag == ChemicalTaken;
    if (phase != Inspecting || ticks < (silver ? 4u : 3u)) return;
    const FieldModel *model = selectedModel();
    if (!model->count) return;
    const Model *m = &model->model;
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
    unsigned cutout = activeFlag == ClassroomKeyTaken ? GL_TEXTURE_COLOR0_TRANSPARENT : 0;
    GFX_TEX_FORMAT = m->textureAddress | (TEXTURE_SIZE_64 << 20) | (m->height << 23) |
                     (GL_RGB16 << 26) | cutout;
    GFX_PAL_FORMAT = m->paletteAddress;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | POLY_FORMAT_LIGHT0);
    glBegin(GL_TRIANGLES);
    unsigned count = model->count;
    const Corner *corners = model->corners;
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
    if (!visible) {
        bgHide(bg);
        lastShown = 0;
        return;
    }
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
                        phase == ScatteredCardsNotice ? scatteredCardsGlyphs : selectedModel()->model.glyphs;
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
            BG_PALETTE[16+i] = glyphColor(white, 1);
            for (unsigned j = 0; j < 2; j++)
                BG_PALETTE[32+j*16+i] = highlight == j ? RGB15(level,0,0) : white;
        }
        lastHighlight = highlight;
    }
    lastShown = visible;
    bgShow(bg);
}
