// SPDX-License-Identifier: GPL-3.0-only
// USA MAP2_S00 MapEvent_CherylsSketchbook and func_800E9470.
// Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include "alley_note.h"
#include "map_scene.h"
#include "player.h"

enum { NoteMark = 875, SchoolCircle = 930 };
static bool complete(void);
static void release(void);
static void finish(bool skipped);
static void draw(int bg, const Glyph *text, const uint16_t *palette, unsigned count);

// VBlank offsets from the USA step 7 transition. The XA command index
// changes with pages 19 and 20, after the player dismisses page 18.
static const SceneCue voices[] = {{1,183,1}, {183,432,183}};
static const Cinematic note = {
    .asset = "schoolnote", .count = 3, .prompts = 1, .cues = voices, .duration = 432,
    .complete = complete, .picture = draw, .release = release, .finish = finish
};
static const Cinematic sketch = {
    .asset = "sketchbook", .count = 2, .complete = complete, .picture = draw, .release = release
};

static Background *image;
static enum { Stop, Kneel, FieldOut, PictureIn, Read, Speak, PictureOut,
              Map, MapOut, FieldIn, Rise } phase;
static unsigned age, page, skip, darkness, skipFrom;
enum { MapIn = 19, Mark = MapIn+128+64+61, Marked = Mark+128, End = Marked+90 };

bool alleyNoteScreen(void)
{
    return image && phase >= PictureIn && phase <= MapOut;
}

bool alleyNoteSkipping(void) { return image && skip; }

static void release(void)
{
    inspectionHidePicture();
    mapSceneRelease();
    free(image);
    image = NULL;
}

bool alleyNoteStart(SceneOpen open, bool take)
{
    if (cinematicActive()) return false;
    FILE *file = open(take ? "toschool" : "sketchart");
    image = inspectionLoadPicture(file);
    if (file) fclose(file);
    if (!image) return false;
    if (take) {
        GameState pose = activeGame;
        gameSetEvent(&pose, NoteMark, true);
        file = open("papermap");
        bool ok = file && mapSceneLoad(file, PaperTown, &pose, SchoolCircle);
        if (file) fclose(file);
        if (!ok) {
            release();
            return false;
        }
    }
    if (!cinematicStart(take ? &note : &sketch, open)) {
        release();
        return false;
    }
    if (take) gameSetEvent(&activeGame, NoteMark, true);
    phase = Stop;
    age = page = skip = darkness = 0;
    return true;
}

static void finish(bool skipped)
{
    (void)skipped;
    gameSetEvent(&activeGame, SchoolNoteTaken, true);
    gameSetEvent(&activeGame, SchoolCircle, true);
    inventoryAdd(ItemNoteToSchool, 1);
}

static bool complete(void)
{
    unsigned pressed = cinematicPressed();
    bool take = cinematicPlaying(&note);
    if (take && !skip && phase >= Kneel && phase <= Map && (pressed & KEY_START)) {
        skip = 1;
        skipFrom = darkness;
    }
    if (skip) {
        if (skip >= 23) {
            playerTick(0, 0, PlayerMove);
            return true;
        }
        darkness = skipFrom+(16-skipFrom)*skip++/23;
        setBrightness(1, -(int)darkness);
        return false;
    }
    age++;
    switch (phase) {
    case Stop:
        playerTick(0, 0, PlayerMove);
        if (playerStopped()) phase = Kneel;
        break;
    case Kneel:
        playerTick(0, 0, PlayerDrainKneel);
        if (playerActionDone(PlayerDrainKneel)) {
            phase = FieldOut;
            age = 0;
        }
        break;
    case FieldOut:
        darkness = 16*age/25;
        if (age == 25) {
            phase = PictureIn;
            age = 0;
        }
        break;
    case PictureIn:
        darkness = 16*(23-age)/23;
        if (age == 23) phase = Read;
        break;
    case Read:
        if (cinematicPrompt(page)) {
            age = 0;
            if (take) phase = Speak;
            else if (++page == sketch.count) {
                inspectionHidePicture();
                phase = FieldIn;
            }
        }
        break;
    case Speak:
        if (age == note.duration) {
            phase = PictureOut;
            age = 0;
        }
        break;
    case PictureOut:
        darkness = 16*age/38;
        if (age == 38) {
            inspectionHidePicture();
            gameSetEvent(&activeGame, SchoolNoteTaken, true);
            phase = Map;
            age = 0;
        }
        break;
    case Map:
        darkness = age < MapIn ? 16*(MapIn-age)/MapIn : 0;
        if (age >= End || (age >= Marked && (pressed & (KEY_A | KEY_B)))) {
            phase = MapOut;
            age = 0;
        }
        break;
    case MapOut:
        darkness = 16*age/23;
        if (age == 23) {
            mapSceneRelease();
            gameSetEvent(&activeGame, SchoolCircle, true);
            phase = FieldIn;
            age = 0;
        }
        break;
    case FieldIn:
        // func_800E9470 returns directly from the second page.
        if (take) darkness = 16*(25-age)/25;
        if (age == (take ? 25 : 5)) phase = Rise;
        break;
    case Rise:
        playerTick(0, 0, PlayerDrainRise);
        return playerActionDone(PlayerDrainRise);
    }
    setBrightness(1, -(int)darkness);
    return false;
}

static void draw(int bg, const Glyph *text, const uint16_t *palette, unsigned count)
{
    if (!alleyNoteScreen()) return;
    if (phase < Map) {
        inspectionPicture(image, phase >= Speak ? 6*256/32 : 128, text, palette, count);
    } else {
        unsigned elapsed = phase == MapOut ? End : age;
        unsigned shade = elapsed > Mark ? elapsed-Mark : 0;
        mapSceneZoom(bg, 0, 116, elapsed > MapIn ? elapsed-MapIn : 0, shade > 128 ? 128 : shade);
    }
}
