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
static const char *title[] = {"LOAD", "CONTINUE", "START", "OPTION"};
static const char *difficulties[] = {"EASY", "NORMAL", "HARD"};

static void choice(MenuScreen *screen, int y, const char *name, bool selected)
{
    int half = menuWidth(screen, name)/2;
    menuCenter(screen, 128, y, MenuWhite, name);
    if (selected) {
        menuText(screen, 120-half, y, MenuWhite, "[");
        menuText(screen, 131+half, y, MenuWhite, "]");
    }
}

static unsigned input(void)
{
    swiWaitForVBlank();
    scanKeys();
    return keysDown() | (keysDownRepeat() & (KEY_UP|KEY_DOWN));
}

static int navigate(int cursor, int count, unsigned keys)
{
    int step = !!(keys & KEY_DOWN)-!!(keys & KEY_UP);
    if (step) fieldAudioPlay(PromptMove);
    return (cursor+count+step)%count;
}

LaunchAction titleMenu(const char *dir, int bg, bool coldBoot, GameState *point)
{
    lightingScreen(false, 0);
    bgHide(0);
    bgHide(bg);
    int newest = checkpointLatest(dir, point);
    if (coldBoot && newest >= 0 && optionsCurrent()->autoLoad) return LaunchSaved;
    MenuArt *art = menuArtRead(dir, "title");
    if (!art) return LaunchFailed;
    MenuScreen *screen = menuOpen(dir, bg);
    if (!screen) { free(art); return LaunchFailed; }
    memcpy(screen->palette, art->palette, sizeof art->palette);
    int first = newest >= 0 ? Load : Start;
    int cursor = newest >= 0 ? Continue : Start;
    int difficulty = 1;
    bool choosing = false;
    LaunchAction action = LaunchFailed;
    keysSetRepeat(20, 6);
    for (;;) {
        memcpy(screen->pixels, art->pixels, sizeof art->pixels);
        if (choosing) {
            for (int i = 0; i < 3; i++) choice(screen, 110+16*i, difficulties[i], difficulty == i);
        } else {
            for (int i = first; i < TitleEntries; i++) choice(screen, 94+16*i, title[i], cursor == i);
        }
        menuPresent(screen);
        unsigned keys;
        do { keys = input(); } while (!keys);
        if (choosing) {
            if (keys & KEY_B) {
                choosing = false;
                fieldAudioPlay(PromptCancel);
            } else if (keys & (KEY_A|KEY_START)) {
                gameStateInit(point);
                point->difficulty = difficulty-1;
                action = LaunchNew;
                break;
            } else difficulty = navigate(difficulty, 3, keys);
            continue;
        }
        if (!(keys & (KEY_A|KEY_START))) {
            cursor = first+navigate(cursor-first, TitleEntries-first, keys);
            continue;
        }
        if (cursor == Continue) {
            action = LaunchSaved;
            break;
        }
        fieldAudioPlay(PromptConfirm);
        if (cursor == Start) choosing = true;
        else if (cursor == Option) {
            if (!optionsMenu(dir)) break;
        } else {
            bgHide(bg);
            NotebookResult result = notebookMenu(dir, true, newest, point);
            if (result == NotebookMissingArt) break;
            if (result == NotebookLoaded) { action = LaunchSaved; break; }
        }
    }
    menuClose(screen);
    free(art);
    if (action != LaunchFailed) fieldAudioPlay(PromptConfirm);
    return action;
}

PauseAction pauseMenu(const char *dir)
{
    static const char *labels[] = {"Resume", "Inventory", "Map", "Option", "Return to Title"};
    static const char *confirm[] = {"No", "Yes"};
    bool leaving = false;
    int cursor = PauseResume;
    PauseAction result = PauseResume;
    keysSetRepeat(20, 6);
    for (;;) {
        MenuScreen *screen = menuOpen(dir, -1);
        if (!screen) return PauseFailed;
        for (;;) {
            int count = leaving ? 2 : PauseTitle+1;
            memset(screen->pixels, 0, sizeof screen->pixels);
            for (int i = 0; i < 16; i++)
                menuBar(screen, 0, 18+i, 256, 1, MenuGradient+15-i);
            menuCenter(screen, 128, 20, MenuWhite, leaving ? "Return to Title?" : "PAUSE");
            if (leaving) menuCenter(screen, 128, 45, MenuWhite, "Unsaved progress will be lost.");
            int top = leaving ? 80 : 49;
            for (int i = 0; i < count; i++)
                choice(screen, top+22*i, leaving ? confirm[i] : labels[i], cursor == i);
            menuPresent(screen);
            unsigned keys;
            do { keys = input(); } while (!keys);
            if (keys & KEY_TOUCH) {
                touchPosition touch;
                touchRead(&touch);
                if (touch.py < top-5 || touch.py >= top-5+22*count) continue;
                cursor = (touch.py-top+5)/22;
                keys |= KEY_A;
            }
            if (keys & (KEY_START|KEY_B)) {
                if (!leaving) { result = PauseResume; break; }
                leaving = false;
                cursor = PauseTitle;
            } else if (!(keys & KEY_A)) cursor = navigate(cursor, count, keys);
            else if (leaving && !cursor) { leaving = false; cursor = PauseTitle; }
            else if (!leaving && cursor == PauseTitle) { leaving = true; cursor = 0; }
            else {
                result = leaving ? PauseTitle : cursor;
                break;
            }
        }
        menuClose(screen);
        if (result != PauseOptions) return result;
        if (!optionsMenu(dir)) return PauseFailed;
    }
}
