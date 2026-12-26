#ifndef SH1_MENU_SCREEN_H
#define SH1_MENU_SCREEN_H
#include <stdbool.h>
#include <stdint.h>

enum { MenuWhite = 192, MenuHighlight = 208, MenuGradient = 224, MenuCustom = 240 };
typedef struct {
    uint8_t widths[84], glyphs[84][16][6];
    uint16_t ink[16];
} MenuFont;

typedef struct {
    char magic[4];
    uint16_t palette[MenuWhite];
    uint8_t pixels[256*192];
} MenuArt;

typedef struct {
    uint8_t pixels[256*192];
    uint16_t palette[256];
    MenuFont font;
    int bg;
} MenuScreen;

// ASCII 39..122, 8 or 10 columns and 10..13 rows.
typedef uint8_t MenuGlyph[13][10];
void menuGlyphMask(const MenuFont *font, unsigned c, int w, int h, MenuGlyph mask);
bool menuFontRead(const char *dir, MenuFont *font);
MenuScreen *menuOpen(const char *dir, int mainBg); // -1 for the touch screen
void menuClose(MenuScreen *screen);
MenuArt *menuArtRead(const char *dir, const char *name);
void menuMovieNotice(MenuScreen *screen, const char *message);
void menuPresent(const MenuScreen *screen);
void menuBar(MenuScreen *screen, int x, int y, int w, int h, uint8_t index);
void menuCyan(MenuScreen *screen);
void menuColorBand(MenuScreen *screen, int x, int y, int w, int h, uint8_t base);
void menuGradientBar(MenuScreen *screen, int x, int y, int w, int h);
int menuWidth(const MenuScreen *screen, const char *s);
void menuText(MenuScreen *screen, int x, int y, unsigned color, const char *s);
void menuCenter(MenuScreen *screen, int x, int y, unsigned color, const char *s);
void menuCaption(MenuScreen *screen, int center, int y, const char *s);
void menuCompact(MenuScreen *screen, int x, int y, const char *s);
#endif
