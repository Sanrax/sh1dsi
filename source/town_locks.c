// SPDX-License-Identifier: GPL-3.0-only
// Adapted from USA MAP2_S00 func_800E9DD8 (Door of Eclipse).
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "town_note.h"
#include "field_audio.h"
#include "game_state.h"
#include "inspection.h"
#include "inventory.h"

// The three bits index g_Gfx_LockTimFileIdxs. The order is independent
// of the key selected in Status and of the order of acquisition.
static const struct { unsigned taken, unlocked, bit; ItemId item; } locks[] = {
    {LionTaken, LionOpen, 4, ItemKeyOfLion},
    {WoodmanTaken, WoodmanOpen, 2, ItemKeyOfWoodman},
    {ScarecrowTaken, ScarecrowOpen, 1, ItemKeyOfScarecrow}
};
static Background *views[8];
static unsigned mask, next, page, age;
static enum { FieldOut, PictureIn, UseKey, KeyMessage, Blend, Pause, Remaining, PictureOut } phase;

static void release(void)
{
    inspectionHidePicture();
    for (unsigned i = 0; i < 8; i++) {
        free(views[i]);
        views[i] = NULL;
    }
}

static void choose(void)
{
    unsigned left = 0;
    for (unsigned i = 0; i < 3; i++) {
        if (mask & locks[i].bit) continue;
        left++;
        if (!gameEvent(&activeGame, locks[i].taken)) continue;
        gameSetEvent(&activeGame, locks[i].unlocked, true);
        inventoryRemove(locks[i].item, 1);
        next = mask | locks[i].bit;
        page = i;
        phase = KeyMessage;
        return;
    }
    if (!left) {
        gameSetEvent(&activeGame, EclipseDoorOpen, true);
        gameSetEvent(&activeGame, DoghouseArrowsOnly, true);
    }
    page = 3 + left; // MAP_MSG 13, 58, 57, 56
    phase = Remaining;
}

// USA step 9 advances by Q12(1/32) through both endpoints. The NTSC
// wait at step 10 takes 61 VBlanks unless Enter or Cancel intervenes.
static bool complete(void)
{
    age++;
    switch (phase) {
    case FieldOut:
        setBrightness(1, -(int)(16*age/45));
        if (age == 45) { phase = PictureIn; age = 0; }
        break;
    case PictureIn:
        setBrightness(1, -(int)(16*(23-age)/23));
        if (age == 23) phase = UseKey;
        break;
    case UseKey:
        choose();
        age = 0;
        break;
    case KeyMessage:
        if (age == 1) fieldAudioPlay(LockClick);
        if (cinematicPrompt(page)) { phase = Blend; age = 0; }
        break;
    case Blend:
        if (age == 33) { mask = next; phase = Pause; age = 0; }
        break;
    case Pause:
        if (age == 61 || cinematicPressed()) phase = UseKey;
        break;
    case Remaining:
        if (cinematicPrompt(page)) { phase = PictureOut; age = 0; }
        break;
    case PictureOut:
        setBrightness(1, -(int)(16*age/23));
        return age == 23;
    }
    return false;
}

static void draw(int bg, const Glyph *text, const uint16_t *palette, unsigned count)
{
    (void)bg;
    if (phase == FieldOut) return;
    if (phase == Blend) inspectionTransition(views[mask], views[next], age);
    else inspectionPicture(views[mask], 128, text, palette, count);
}

static const Cinematic scene = {
    .asset = "locktext", .count = 7, .complete = complete, .picture = draw,
    .release = release, .buttons = KEY_A | KEY_B
};

bool townLocksVisible(void) { return cinematicPlaying(&scene) && phase != FieldOut; }

static bool loadView(FILE *file, unsigned index)
{
    if (fseek(file, index*(4+sizeof(Background)), SEEK_SET)) return false;
    views[index] = inspectionLoadPicture(file);
    return views[index] != NULL;
}

bool townLocksStart(SceneOpen open)
{
    if (cinematicActive() || gameEvent(&activeGame, EclipseDoorOpen)) return false;
    FILE *file = open("lockviews");
    if (!file) return false;
    mask = 0;
    for (unsigned i = 0; i < 3; i++)
        if (gameEvent(&activeGame, locks[i].unlocked)) mask |= locks[i].bit;
    // Read only reachable views (at most four) before committing a key.
    // A failed read leaves the inventory and all three locks untouched.
    unsigned needed = mask;
    bool ok = loadView(file, needed);
    for (unsigned i = 0; ok && i < 3; i++) {
        if ((needed & locks[i].bit) || !gameEvent(&activeGame, locks[i].taken)) continue;
        needed |= locks[i].bit;
        ok = loadView(file, needed);
    }
    fclose(file);
    if (!ok || !cinematicStart(&scene, open)) {
        release();
        return false;
    }
    phase = FieldOut;
    age = 0;
    return true;
}
