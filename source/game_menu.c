// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 events/title.c, SaveScreen_AutoLoadSaveSelect.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "field_audio.h"
#include "game_menu.h"
#include "lighting.h"
#include "menu_screen.h"
#include "notebook.h"
#include "movie.h"
#include "options.h"

typedef enum { Load, Continue, Start, Option, TitleEntries } TitleEntry;
static const char *const title[] = {"LOAD", "CONTINUE", "NEW GAME", "OPTION"};
static const char *const difficulties[] = {"EASY", "NORMAL", "HARD", "BACK"};
enum { Row = 32, Left = 40, Width = 176 };

static void showTitle(int bg, const MenuArt *art)
{
    DC_FlushRange(art->pixels, sizeof art->pixels);
    swiWaitForVBlank();
    memcpy(BG_PALETTE, art->palette, sizeof art->palette);
    dmaCopyWords(3, art->pixels, bgGetGfxPtr(bg), sizeof art->pixels);
    bgShow(bg);
    setBrightness(1, 0);
}

static int choose(MenuScreen *screen, const char *const *labels, int first, int cursor, bool difficulty)
{
    int count = TitleEntries-first, top = 92-count*Row/2;
    keysSetRepeat(20, 6);
    for (;;) {
        memset(screen->pixels, 0, sizeof screen->pixels);
        if (difficulty) menuCenter(screen, 128, 7, MenuWhite, "Difficulty");
        for (int i = first; i < TitleEntries; i++) {
            int y = top+(i-first)*Row;
            // FONT16 capitals occupy nine full LCD rows. Align the
            // selection to their ink, excluding the descender space.
            int center = y+(Row-1)/2;
            if (i == cursor) {
                menuGradientBar(screen, Left, center-13, Width, 27);
                // FONT16 uses the ASCII bracket slots for punctuation.
                for (int side = 0; side < 2; side++) {
                    int x = side ? Left+Width-14 : Left+9;
                    menuBar(screen, x+4*side, center-5, 1, 11, MenuWhite+13);
                    menuBar(screen, x, center-5, 5, 1, MenuWhite+13);
                    menuBar(screen, x, center+5, 5, 1, MenuWhite+13);
                }
            }
            menuCenter(screen, 128, center-4, MenuWhite, labels[i]);
        }
        menuCompact(screen, 6, 176, "SH1DSi Build " BUILD_ID);
        menuPresent(screen);
        unsigned keys;
        do {
            swiWaitForVBlank();
            scanKeys();
            keys = keysDown() | (keysDownRepeat() & (KEY_UP|KEY_DOWN));
        } while (!keys);
        if (keys & KEY_TOUCH) {
            touchPosition touch;
            touchRead(&touch);
            if (touch.px < Left || touch.px >= Left+Width || touch.py < top || touch.py >= top+Row*count)
                continue;
            return first+(touch.py-top)/Row;
        }
        if (difficulty && (keys & KEY_B)) return 3;
        if (keys & (KEY_A|KEY_START)) return cursor;
        int step = !!(keys & KEY_DOWN)-!!(keys & KEY_UP);
        if (step) fieldAudioPlay(PromptMove);
        cursor = first+(cursor-first+count+step)%count;
    }
}

static uint16_t skipInk[16];
static unsigned pulseStart;

static void pulseSkip(void)
{
    // The system clock runs at 523656 Hz. One cosine cycle takes about
    // two seconds. Keep at least half the original text intensity.
    unsigned elapsed = (unsigned)systemCounterGetTicks()-pulseStart;
    int scale = 3072 + cosLerp((elapsed >> 5) & 32767)/4;
    for (int i = 1; i < 16; i++) {
        int level = ((skipInk[i] & 31)*scale + 2048) >> 12;
        BG_PALETTE_SUB[MenuWhite+i] = RGB15(level, level, level);
    }
}

// The warning precedes the two white logo screens in Main and B_KONAMI.
// A skips the entire cold boot sequence. Never feed it to the title menu.
static bool splashScreens(FILE *file, int bg, MenuScreen *screen, bool *skipped)
{
    char magic[4];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHBT", 4)) return false;
    menuCenter(screen, 128, 90, MenuWhite, "Press A to Skip");
    menuPresent(screen);
    memcpy(skipInk, screen->font.ink, sizeof skipInk);
    pulseStart = systemCounterGetTicks();
    for (int i = 0; i < 3; i++) {
        setBrightness(1, -16);
        bgHide(bg);
        uint16_t palette[256];
        if (fread(palette, sizeof palette, 1, file) != 1 ||
            fread(screen->pixels, sizeof screen->pixels, 1, file) != 1) return false;
        DC_FlushRange(screen->pixels, sizeof screen->pixels);
        memcpy(BG_PALETTE, palette, sizeof palette);
        dmaCopyWords(3, screen->pixels, bgGetGfxPtr(bg), sizeof screen->pixels);
        bgShow(bg);
        unsigned fade = i ? 24 : 64;
        for (unsigned tick = 0; tick < 180+fade; tick++) {
            swiWaitForVBlank();
            pulseSkip();
            scanKeys();
            if (keysDown() & (KEY_A|KEY_TOUCH)) {
                *skipped = true;
                return true;
            }
            int dark = tick < fade ? fade-tick : tick > 180 ? tick-180 : 0;
            setBrightness(1, -(16*dark/(int)fade));
        }
    }
    return true;
}

static bool bootSequence(FieldAudioOpen open, int bg, MenuScreen *screen, bool *autoLoad)
{
    FILE *file = open("boot");
    if (!file) return false;
    bool skipped = false;
    bool ok = splashScreens(file, bg, screen, &skipped);
    fclose(file);
    bgHide(bg);
    if (skipped) *autoLoad = false;
    if (ok && !skipped && !*autoLoad) {
        file = open("introfilm");
        if (!file || !moviePlayIntro(file, pulseSkip))
            menuMovieNotice(screen, file ? movieError() : "Cannot open introfilm.dat");
        if (file) fclose(file);
    }
    setBrightness(1, 0);
    return ok;
}

LaunchAction titleMenu(const char *dir, int bg, FieldAudioOpen bootAssets, GameState *point)
{
    lightingScreen(false);
    bgHide(0);
    bgHide(bg);
    int newest = checkpointLatest(dir, point);
    MenuScreen *screen = menuOpen(dir, -1);
    if (!screen) return LaunchFailed;
    if (bootAssets) {
        bool autoLoad = newest >= 0 && optionsCurrent()->autoLoad;
        bool ok = bootSequence(bootAssets, bg, screen, &autoLoad);
        if (!ok || autoLoad) {
            menuClose(screen);
            return ok ? LaunchSaved : LaunchFailed;
        }
    }
    MenuArt *art = menuArtRead(dir, "title");
    if (!art) { menuClose(screen); return LaunchFailed; }
    showTitle(bg, art);
    int first = newest >= 0 ? Load : Start;
    int cursor = newest >= 0 ? Continue : Start;
    LaunchAction action = LaunchFailed;
    for (;;) {
        cursor = choose(screen, title, first, cursor, false);
        if (cursor == Continue) {
            action = LaunchSaved;
            break;
        }
        fieldAudioPlay(PromptConfirm);
        if (cursor == Start) {
            int level = choose(screen, difficulties, 0, 1, true);
            if (level == 3) {
                fieldAudioPlay(PromptCancel);
                continue;
            }
            gameStateInit(point);
            point->difficulty = level-1;
            // Hold L while confirming difficulty for the Midwich development start.
            action = keysHeld() & KEY_L ? LaunchQuick : LaunchNew;
            break;
        } else if (cursor == Option) {
            if (optionsMenu(dir, false) == OptionsFailed) break;
        } else {
            bgHide(bg);
            setBrightness(2, -16);
            NotebookResult result = notebookMenu(dir, true, newest, point);
            if (result == NotebookMissingArt) break;
            if (result == NotebookLoaded) { action = LaunchSaved; break; }
            showTitle(bg, art);
        }
    }
    menuClose(screen);
    bgHide(bg);
    free(art);
    if (action != LaunchFailed) fieldAudioPlay(PromptConfirm);
    return action;
}
