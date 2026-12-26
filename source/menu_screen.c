#include "music.h"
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
        screen->palette[MenuGradient+i] = RGB15(i/4, i/3, 2*i/3);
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
    musicUpdate(true);
    bool sub = screen->bg >= 4;
    memcpy(sub ? BG_PALETTE_SUB : BG_PALETTE, screen->palette, sizeof screen->palette);
    dmaCopyWords(3, screen->pixels, bgGetGfxPtr(screen->bg), sizeof screen->pixels);
    bgShow(screen->bg);
    if (sub) setBrightness(2, 0);
}

// The movie has already released its channels and restored the bitmap mode.
// Leave enough time to read the failure on hardware, then resume the story.
void menuMovieNotice(MenuScreen *screen, const char *message)
{
    memset(screen->pixels, 0, sizeof screen->pixels);
    menuCenter(screen, 128, 75, MenuWhite, "Skipping movie");
    menuCenter(screen, 128, 100, MenuWhite, message);
    menuPresent(screen);
    if (screen->bg < 4) setBrightness(1, 0);
    for (unsigned i = 0; i < 150; i++) {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & (KEY_A | KEY_START | KEY_TOUCH)) break;
    }
    if (screen->bg < 4) setBrightness(1, -16);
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

void menuColorBand(MenuScreen *screen, int x, int y, int w, int h, uint8_t base)
{
    // USA 1.1 Gfx_Inventory_2dBackgroundDraw joins two cyan ramps at
    // their brightest horizontal edge. Sample at the center of each row.
    for (int row = 0; row < h; row++) {
        int depth = row < h/2 ? row : h-1-row;
        int brightness = (2*depth+1)*15/((h-1)|1);
        menuBar(screen, x, y+row, w, 1, base+brightness);
    }
}

void menuGradientBar(MenuScreen *screen, int x, int y, int w, int h)
{
    menuColorBand(screen, x, y, w, h, MenuGradient);
}

static unsigned advance(const MenuScreen *screen, unsigned c)
{
    return (c >= 39 && c <= 122) ? screen->font.widths[c-39] : 6;
}

static int textWidth(const MenuScreen *screen, const char *s, int cell)
{
    int width = 0;
    while (*s && *s != '\n') width += advance(screen, (unsigned char)*s++);
    return (width*cell+6)/12;
}

int menuWidth(const MenuScreen *screen, const char *s)
{
    return textWidth(screen, s, 8);
}

static int ink(const uint8_t *row, int column)
{
    return (row[column/2] >> (4*(column&1))) & 15;
}

// Area sample FONT16 at a fixed phase so stems keep the same weight
// wherever the original variable-width bearings put the character.
void menuGlyphMask(const MenuFont *font, unsigned c, int w, int h, MenuGlyph mask)
{
    // Carry the source position across samples to avoid ARM9 divides.
    int row = 0, bottom = h;
    for (int v = 0; v < h; v++) {
        int column[12] = {0};
        for (int top = v*16; top < (v+1)*16;) {
            int end = bottom < (v+1)*16 ? bottom : (v+1)*16;
            const uint8_t *src = font->glyphs[c-39][row];
            for (int i = 0; i < 12; i++) column[i] += ink(src, i)*(end-top);
            if (end == bottom) { row++; bottom += h; }
            top = end;
        }
        uint8_t *dest = mask[v];
        int col = 0, weight = w;
        for (int u = 0; u < w; u++) {
            int value = column[col]*weight+column[col+1]*(12-weight);
            int intensity = (value+96)/192;
            dest[u] = intensity;
            weight -= 12;
            while (weight <= 0) { col++; weight += w; }
        }
    }
}

static void drawText(MenuScreen *screen, int x, int y, unsigned color, const char *s, int w, int h)
{
    int pos = 0;
    for (; *s; s++) {
        unsigned c = (unsigned char)*s;
        if (c == '\n') { y += h; pos = 0; continue; }
        int left = x+(pos*w+6)/12;
        pos += advance(screen, c);
        if (c < 39 || c > 122 || left < 0 || left+w > 256 || y < 0 || y+h > 192) continue;
        MenuGlyph mask;
        menuGlyphMask(&screen->font, c, w, h, mask);
        for (int v = 0; v < h; v++) {
            uint8_t *dest = screen->pixels+(y+v)*256+left;
            for (int u = 0; u < w; u++)
                if (mask[v][u]) dest[u] = color+mask[v][u];
        }
    }
}

void menuText(MenuScreen *screen, int x, int y, unsigned color, const char *s)
{
    drawText(screen, x, y, color, s, 8, 12);
}

void menuCenter(MenuScreen *screen, int x, int y, unsigned color, const char *s)
{
    menuText(screen, x-menuWidth(screen, s)/2, y, color, s);
}

void menuCaption(MenuScreen *screen, int center, int y, const char *s)
{
    drawText(screen, center-textWidth(screen, s, 10)/2, y, MenuWhite, s, 10, 10);
}

void menuCompact(MenuScreen *screen, int x, int y, const char *s)
{
    drawText(screen, x, y, MenuWhite, s, 8, 10);
}
