#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu_screen.h"

_Static_assert(sizeof(MenuArt) == 49540, "menu background layout");

MenuArt *menuArtRead(const char *dir, const char *name)
{
    char path[64];
    snprintf(path, sizeof path, "%s/%s.dat", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    MenuArt *art = malloc(sizeof *art);
    bool ok = art && fread(art, sizeof *art, 1, f) == 1 && !memcmp(art->magic, "SHUI", 4) &&
              fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (ok) return art;
    free(art);
    return NULL;
}

MenuScreen *menuOpen(const char *dir, int mainBg)
{
    MenuScreen *screen = calloc(1, sizeof *screen);
    if (!screen || !menuFontRead(dir, &screen->font)) {
        free(screen);
        return NULL;
    }
    for (unsigned i = 0; i < 16; i++) {
        unsigned v = screen->font.ink[i] & 31;
        screen->palette[MenuWhite+i] = RGB15(v, v, v);
        screen->palette[MenuHighlight+i] = RGB15(v, v/3, v/4);
        screen->palette[MenuGradient+i] = RGB15(i, i, i);
    }
    if (mainBg >= 0) {
        bgHide(0);
        bgHide(mainBg);
        screen->bg = mainBg;
        return screen;
    }
    // H and I back exactly the 192 visible rows. Never clear a full 256 rows.
    setBrightness(2, -16);
    videoSetModeSub(MODE_5_2D);
    vramSetBankH(VRAM_H_SUB_BG);
    vramSetBankI(VRAM_I_SUB_BG_0x06208000);
    screen->bg = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    return screen;
}

void menuPresent(const MenuScreen *screen)
{
    DC_FlushRange(screen->pixels, sizeof screen->pixels);
    swiWaitForVBlank();
    bool sub = screen->bg >= 4;
    memcpy(sub ? BG_PALETTE_SUB : BG_PALETTE, screen->palette, sizeof screen->palette);
    dmaCopyWords(3, screen->pixels, bgGetGfxPtr(screen->bg), sizeof screen->pixels);
    bgShow(screen->bg);
    if (sub) setBrightness(2, 0);
}

void menuClose(MenuScreen *screen)
{
    if (screen->bg >= 4) setBrightness(2, -16);
    bgHide(screen->bg);
    free(screen);
}

void menuBar(MenuScreen *screen, int x, int y, int w, int h, uint8_t index)
{
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x+w > 256 || y+h > 192) return;
    for (int row = y; row < y+h; row++) memset(screen->pixels+row*256+x, index, w);
}

void menuCyan(MenuScreen *screen)
{
    for (int i = 0; i < 16; i++) screen->palette[MenuGradient+i] = RGB15(0, 16*i/15, 24*i/15);
}

void menuGradientBar(MenuScreen *screen, int x, int y, int w, int h)
{
    for (int i = 0; i < 16; i++) {
        int start = w*i/16, end = w*(i+1)/16;
        menuBar(screen, x+start, y, end-start, h, MenuGradient+15-i);
    }
}

static unsigned advance(const MenuScreen *screen, unsigned c)
{
    return (c >= 39 && c <= 122) ? screen->font.widths[c-39] : 6;
}

int menuWidth(const MenuScreen *screen, const char *s)
{
    int width = 0;
    while (*s && *s != '\n') width += advance(screen, (unsigned char)*s++);
    return (width*2+1)/3;
}

static int ink(const uint8_t *row, int column)
{
    return (row[column/2] >> (4*(column&1))) & 15;
}

// Fit the original 12x16 glyphs into an 8x12 cell. Preserve fractional
// bearings across each line and clip long names before indexing the bitmap.
void menuText(MenuScreen *screen, int x, int y, unsigned color, const char *s)
{
    int pos = 0;
    for (; *s; s++) {
        unsigned c = (unsigned char)*s;
        if (c == '\n') { y += 12; pos = 0; continue; }
        int left = x+(pos*2+1)/3;
        pos += advance(screen, c);
        if (c < 39 || c > 122 || left < 0 || left+8 > 256 || y < 0 || y+12 > 192) continue;
        for (int v = 0; v < 12; v++) {
            // Area sample a 3/2 by 4/3 footprint to keep thin stems visible.
            const uint8_t *row = screen->font.glyphs[c-39][4*v/3];
            const uint8_t *next = screen->font.glyphs[c-39][4*v/3+1];
            uint8_t *dest = screen->pixels+(y+v)*256+left;
            int wy = 1+v%3;
            for (int u = 0; u < 8; u++) {
                int col = 3*u/2, wx = 1+u%2;
                int a = ink(row, col)*(3-wx) + ink(row, col+1)*wx;
                int b = ink(next, col)*(3-wx) + ink(next, col+1)*wx;
                int intensity = (a*(4-wy)+b*wy+6)/12;
                if (intensity) dest[u] = color+intensity;
            }
        }
    }
}

void menuCenter(MenuScreen *screen, int x, int y, unsigned color, const char *s)
{
    menuText(screen, x-menuWidth(screen, s)/2, y, color, s);
}
