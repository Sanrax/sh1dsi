// SPDX-License-Identifier: GPL-3.0-only
// USA MAP2_S00 MapEvent_CutsceneExitCafe, event 8.
// Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include "cafe_exit.h"
#include "map_scene.h"
#include "player.h"

enum { CafeArrow = 870, CafeSign = 872, CherylMark = 874 };
static const CameraPose cafeExitView = {63651,-6144,227901,79544,-7168,231833};
static CameraPose view(void) { return cafeExitView; }
static bool complete(void);
static void draw(int bg);
static void finish(bool skipped);

static const Cinematic scene = {
    .asset = "cafeexit", .count = 1, .complete = complete, .view = view,
    .border = BorderForce, .draw = draw, .release = mapSceneRelease, .finish = finish
};

// USA VBlank intervals from steps 3–14. The converted sheet is read at
// entry so a slow SD read cannot stall a fade or the zoom animation.
enum { Seek = 2, Black = Seek+36, Reveal = Black+58, Boxes = Reveal+18,
       Zoom = Boxes+128, Hold = Zoom+64, Mark = Hold+61, Marked = Mark+128,
       End = Marked+91, MapFade = 23, Unload = 1, Close = 5, Return = 2 };
static enum { Question, Showing, Skipping } phase;
static unsigned age, fadeAt, fadeLength, fadeFrom;

bool cafeExitActive(void) { return cinematicPlaying(&scene); }
bool cafeExitMapActive(void) { return cafeExitActive() && phase == Showing && age >= Reveal; }

bool cafeExitStart(SceneOpen open)
{
    if (cinematicActive()) return false;
    GameState pose = activeGame;
    gameSetEvent(&pose, CafeArrow, true);
    gameSetEvent(&pose, CafeSign, true);
    FILE *file = open("papermap");
    bool loaded = file && mapSceneLoad(file, PaperTown, &pose, CherylMark);
    if (file) fclose(file);
    if (!loaded || !cinematicStart(&scene, open)) {
        mapSceneRelease();
        return false;
    }
    gameSetEvent(&activeGame, CafeExitSeen, true);
    gameSetEvent(&activeGame, CafeArrow, true);
    gameSetEvent(&activeGame, CafeSign, true);
    phase = Question;
    age = 0;
    fadeAt = End;
    fadeLength = MapFade;
    fadeFrom = 0;
    return true;
}

static void finish(bool skipped)
{
    (void)skipped;
    gameSetEvent(&activeGame, CherylMark, true);
    // vcReturnPreAutoCamWork(false), road 26. Keep the manual eye.
    playerContinueSceneCamera(cafeExitView, playerRoadHeading(), 4*4096, 4096/30);
}

static unsigned darkness(void)
{
    if (phase == Question || age < Seek) return 0;
    if (age < Black) return 16*(age-Seek)/(Black-Seek);
    if (age < Reveal) return 16;
    if (age < Boxes) return 16*(Boxes-age)/(Boxes-Reveal);
    return 0;
}

static bool complete(void)
{
    unsigned pressed = cinematicPressed();
    age++;
    if (phase == Question) {
        if (pressed & KEY_START) {
            cinematicDismissPrompt();
            phase = Skipping;
            age = fadeAt = 0;
            fadeLength = 24;
        } else if (cinematicReadLine()) {
            phase = Showing;
            age = 0;
        } else {
            setBrightness(1, 0);
            playerTick(0, 0, PlayerMove);
            return false;
        }
    }
    // Start is ignored during the seek. Enter/cancel can shorten only
    // the hold after the marking has reached its full intensity.
    if (cafeExitMapActive() && age < fadeAt &&
        ((pressed & KEY_START) || (age >= Marked && (pressed & (KEY_A | KEY_B))))) {
        fadeAt = age;
        fadeFrom = darkness();
    }
    unsigned extra = phase == Showing ? Unload+Close : 0;
    if (age >= fadeAt+fadeLength+extra+Return) return true;
    if (!cafeExitMapActive()) playerTick(0, 0, PlayerMove);
    unsigned shade = age >= fadeAt ? fadeFrom+(16-fadeFrom)*(age-fadeAt)/fadeLength : darkness();
    setBrightness(1, -(int)(shade > 16 ? 16 : shade));
    return false;
}

static void draw(int bg)
{
    if (cafeExitMapActive()) {
        unsigned mark = age > Mark ? age-Mark : 0;
        mapSceneZoom(bg, 72, 16, age > Boxes ? age-Boxes : 0, mark > 128 ? 128 : mark);
    }
}
