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
    for (int i = 0; i < 16; i++)
        screen->palette[MenuGradient+i] = RGB15(i/4, i/3, 2*i/3);
    keysSetRepeat(20, 6);
    for (;;) {
        memset(screen->pixels, 0, sizeof screen->pixels);
        if (difficulty) menuCenter(screen, 128, 7, MenuWhite, "Difficulty");
        for (int i = first; i < TitleEntries; i++) {
            int y = top+(i-first)*Row;
            if (i == cursor) {
                menuGradientBar(screen, Left, y+2, Width, Row-4);
                // FONT16 uses the ASCII bracket slots for punctuation.
                for (int side = 0; side < 2; side++) {
                    int x = side ? Left+Width-14 : Left+9;
                    menuBar(screen, x+4*side, y+10, 1, 12, MenuWhite+13);
                    menuBar(screen, x, y+10, 5, 1, MenuWhite+13);
                    menuBar(screen, x, y+21, 5, 1, MenuWhite+13);
                }
            }
            menuCenter(screen, 128, y+10, MenuWhite, labels[i]);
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

LaunchAction titleMenu(const char *dir, int bg, bool coldBoot, GameState *point)
{
    lightingScreen(false);
    bgHide(0);
    bgHide(bg);
    int newest = checkpointLatest(dir, point);
    if (coldBoot && newest >= 0 && optionsCurrent()->autoLoad) return LaunchSaved;
    MenuArt *art = menuArtRead(dir, "title");
    if (!art) return LaunchFailed;
    MenuScreen *screen = menuOpen(dir, -1);
    if (!screen) { free(art); return LaunchFailed; }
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
            action = LaunchNew;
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
