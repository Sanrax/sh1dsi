// SPDX-License-Identifier: GPL-3.0-only
// Presentation follows SysState_GameOver_Update.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game_over.h"
#include "lighting.h"

enum { Tips = 15 };
typedef struct {
    uint16_t palette[16];
    uint8_t pixels[256*192/2];
} Page;
_Static_assert(sizeof(Page) == 24608, "game-over page layout");

static void present(int bg, const Page *page)
{
    uint16_t *screen = bgGetGfxPtr(bg);
    for (unsigned i = 0; i < sizeof page->pixels; i++) {
        unsigned both = page->pixels[i];
        screen[i] = (both & 15) | ((both & 240) << 4);
    }
    memcpy(BG_PALETTE, page->palette, sizeof page->palette);
}

static void fade(unsigned duration, bool black)
{
    for (unsigned age = 1; age <= duration; age++) {
        swiWaitForVBlank();
        setBrightness(1, -(int)(16*(black ? age : duration-age)/duration));
        scanKeys();
    }
}

static void hold(unsigned duration)
{
    for (unsigned age = 0; age < duration; age++) {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & (KEY_A | KEY_B)) return;
    }
}

bool gameOver(const char *directory)
{
    char path[64], magic[4];
    int length = snprintf(path, sizeof path, "%s/gameover.dat", directory);
    if (length < 0 || (size_t)length >= sizeof path) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    Page *pages = malloc(2*sizeof *pages);
    static unsigned nextTip;
    bool valid = pages && fread(magic, sizeof magic, 1, file) == 1 &&
                 !memcmp(magic, "SHGO", 4) && fread(pages, sizeof *pages, 1, file) == 1 &&
                 !fseek(file, (1+nextTip)*sizeof *pages+4, SEEK_SET) &&
                 fread(pages+1, sizeof *pages, 1, file) == 1;
    fclose(file);
    if (valid) {
        nextTip = (nextTip+1)%Tips;
        fade(30, true);
        lightingScreen(false, 0);
        bgHide(0);
        int bg = bgInitHidden(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
        bgSetPriority(bg, 0);
        present(bg, pages);
        bgShow(bg);
        fade(30, false);
        hold(240);
        fade(32, true);
        present(bg, pages+1);
        fade(30, false);
        hold(480);
        fade(32, true);
        bgHide(bg);
        setBrightness(1, 0);
    }
    free(pages);
    return valid;
}
