// SPDX-License-Identifier: GPL-3.0-only
// USA MAP2_S00 MapEvent_CherylsSketchbook and func_800E9470.
// MapEvent_DoghouseNote and MapEvent_DoghouseKeyTake use the same reach and stills.
// Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "town_note.h"
#include "map_scene.h"
#include "player.h"

enum { NoteMark = 875, SchoolCircle = 930 };
static bool complete(void);
static void release(void);
static void finish(bool skipped);
static void giveClue(bool skipped);
static void copyKeyMap(bool skipped);
static void draw(int bg, const Glyph *text, const uint16_t *palette, unsigned count);

// VBlank offsets from the USA step 7 transition. The XA command index
// changes with pages 19 and 20, after the player dismisses page 18.
static const SceneCue voices[] = {{1,183,1}, {183,432,183}};
static const Cinematic note = {
    .asset = "schoolnote", .count = 3, .prompts = 1, .cues = voices, .duration = 432,
    .complete = complete, .picture = draw, .release = release, .finish = finish
};
static const Cinematic sketch = {
    .asset = "sketchbook", .count = 2, .complete = complete, .picture = draw, .release = release,
    .buttons = KEY_A | KEY_B
};
static const Cinematic clue = {
    .asset = "dogclue", .count = 1, .complete = complete, .picture = draw, .release = release,
    .buttons = KEY_A | KEY_B, .finish = giveClue
};
// USA MAP2_S00 func_800EA6E0 uses the wall picture directly, without
// the ground pickup animation. Page 54 replaces pages 52/53 on re-entry.
static const Cinematic wall = {
    .asset = "keymaptext", .count = 3, .complete = complete, .picture = draw, .release = release,
    .buttons = KEY_A | KEY_B, .finish = copyKeyMap
};
static const Cinematic kennel = {
    .complete = complete, .picture = draw, .release = release, .buttons = KEY_A | KEY_B | KEY_UP | KEY_DOWN
};

static Background *image;
static InspectionChoice *choice;
static enum { Stop, Kneel, FieldOut, PictureIn, Read, Speak, PictureOut,
              Map, MapOut, FieldIn, Rise } phase;
static unsigned age, page, skip, darkness, skipFrom;
enum { MapIn = 19, Mark = MapIn+128+64+61, Marked = Mark+128, End = Marked+90 };

bool townNoteScreen(void)
{
    return image && phase >= PictureIn && phase <= MapOut;
}

bool townNoteFadesOnReturn(void) { return image && (skip || cinematicPlaying(&wall)); }

static void release(void)
{
    inspectionHidePicture();
    mapSceneRelease();
    free(choice);
    choice = NULL;
    free(image);
    image = NULL;
}

bool townNoteStart(SceneOpen open, TownInspection action)
{
    static const struct { const Cinematic *scene; const char *image; } entries[] = {
        [SchoolNote] = {&note, "toschool"}, [Sketchbook] = {&sketch, "sketchart"},
        [DoghouseNote] = {&clue, "stkennel"}, [Kennel] = {&kennel, "inkennel"},
        [WallKeyMap] = {&wall, "keymap"}
    };
    if (cinematicActive() || (unsigned)action >= sizeof entries/sizeof *entries) return false;
    // The alley pickup bank includes clips 59/60. On the streets this
    // motion shares the player's event frames with other overlays.
    if (action == DoghouseNote || action == Kennel) {
        char tag[4];
        FILE *motion = open("townreach");
        bool valid = motion && fread(tag, 4, 1, motion) && !memcmp(tag, "SHTG", 4) &&
                     playerLoadDrainAnimation(motion);
        if (motion) fclose(motion);
        if (!valid) return false;
    }
    FILE *file = open(entries[action].image);
    image = inspectionLoadPicture(file);
    if (image && action == Kennel) choice = inspectionLoadChoice(file);
    if (file) fclose(file);
    if (!image || (action == Kennel && !choice)) {
        release();
        return false;
    }
    if (action == SchoolNote) {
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
    if (!cinematicStart(entries[action].scene, open)) {
        release();
        return false;
    }
    if (action == SchoolNote) gameSetEvent(&activeGame, NoteMark, true);
    phase = action == WallKeyMap ? FieldOut : Stop;
    page = action == WallKeyMap && gameEvent(&activeGame, FinneyKeyArrow) ? 2 : 0;
    age = skip = darkness = 0;
    return true;
}

static void finish(bool skipped)
{
    (void)skipped;
    gameSetEvent(&activeGame, SchoolNoteTaken, true);
    gameSetEvent(&activeGame, SchoolCircle, true);
    inventoryAdd(ItemNoteToSchool, 1);
}

static void giveClue(bool skipped)
{
    (void)skipped;
    inventoryAdd(ItemNoteDoghouse, 1);
}

static void copyKeyMap(bool skipped)
{
    (void)skipped;
    gameSetEvent(&activeGame, FinneyKeyArrow, true);
    gameSetEvent(&activeGame, DogYardKeyLine, true);
    gameSetEvent(&activeGame, EllroyKeyCircle, true);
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
    case FieldOut: {
        unsigned length = cinematicPlaying(&wall) ? 45 : 25;
        darkness = 16*age/length;
        if (age == length) {
            if (cinematicPlaying(&clue)) gameSetEvent(&activeGame, DoghouseNoteTaken, true);
            phase = PictureIn;
            age = 0;
        }
        break;
    }
    case PictureIn:
        darkness = 16*(23-age)/23;
        if (age == 23) phase = Read;
        break;
    case Read:
        if (choice) {
            bool accepted;
            if (!inspectionChoiceTick(choice, pressed, &accepted)) break;
            if (accepted && inventoryAdd(ItemHouseKey, 1)) {
                gameSetEvent(&activeGame, HouseKeyTaken, true);
                inventoryRemove(ItemNoteDoghouse, 1);
            }
            phase = PictureOut;
            age = 0;
        } else if (cinematicPrompt(page)) {
            age = 0;
            if (take) phase = Speak;
            else if (cinematicPlaying(&clue)) phase = PictureOut;
            else if (cinematicPlaying(&wall)) {
                if (++page >= 2) phase = PictureOut;
            } else if (++page == sketch.count) {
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
    case PictureOut: {
        unsigned length = take ? 38 : 23;
        darkness = 16*age/length;
        if (age == length) {
            inspectionHidePicture();
            if (cinematicPlaying(&wall)) return true;
            if (take) gameSetEvent(&activeGame, SchoolNoteTaken, true);
            phase = take ? Map : FieldIn;
            age = 0;
        }
        break;
    }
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
        if (cinematicPlaying(&sketch)) {
            if (age == 5) phase = Rise;
        } else {
            darkness = 16*(25-age)/25;
            if (age == 25) phase = Rise;
        }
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
    if (!townNoteScreen()) return;
    if (phase < Map) {
        if (choice && phase == Read) inspectionChoiceDraw(choice, image);
        else {
            unsigned gamma = 128;
            if (cinematicPlaying(&wall)) gamma = 9*256/32;
            else if (phase >= Speak && cinematicPlaying(&note)) gamma = 6*256/32;
            inspectionPicture(image, gamma, text, palette, count);
        }
    } else {
        unsigned elapsed = phase == MapOut ? End : age;
        unsigned shade = elapsed > Mark ? elapsed-Mark : 0;
        mapSceneZoom(bg, 0, 116, elapsed > MapIn ? elapsed-MapIn : 0, shade > 128 ? 128 : shade);
    }
}
