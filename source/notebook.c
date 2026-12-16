// The first visit follows SysState_SaveMenu_Update. The save screen uses
// the USA background and 12x16 font at the native 4:3 pixel scale.
#include "music.h"
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "notebook.h"
#include "lighting.h"
#include "menu_screen.h"
#include <stddef.h>
#include "room.h"

typedef struct {
    char magic[4], intro[128];
    MenuFont type;
    uint16_t colors[256];
    uint8_t image[256*192];
} Art;
_Static_assert(sizeof(Art) == 57976, "notebook file layout");

static FILE *openNotebook(const char *dir)
{
    char path[64];
    snprintf(path, sizeof path, "%s/notebook.dat", dir);
    return fopen(path, "rb");
}

// Reuse the notebook's USA 1.1 font without loading the entire save screen.
bool menuFontRead(const char *dir, MenuFont *font)
{
    FILE *f = openNotebook(dir);
    if (!f) return false;
    char magic[4];
    bool ok = fread(magic, sizeof magic, 1, f) == 1 && !memcmp(magic, "SHN1", 4) &&
              !fseek(f, offsetof(Art, type), SEEK_SET) && fread(font, sizeof *font, 1, f) == 1;
    fclose(f);
    return ok;
}

static Art *readArt(const char *dir)
{
    FILE *f = openNotebook(dir);
    if (!f) return NULL;
    Art *a = malloc(sizeof *a);
    bool ok = a && fread(a, sizeof *a, 1, f) == 1 && !memcmp(a->magic, "SHN1", 4) &&
              memchr(a->intro, 0, sizeof a->intro) && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (ok) return a;
    free(a);
    return NULL;
}

static unsigned advance(const Art *a, unsigned c)
{
    return (c >= 39 && c <= 122) ? a->type.widths[c-39] : 6;
}

// Coordinates are in the original 320x240 image. Sample each LCD pixel's
// center so moving a glyph by one PS1 pixel preserves the correct bearing.
typedef enum { NormalInk, SelectedInk, GoldInk } NotebookInk;

static void glyph(const Art *a, uint16_t *screen, unsigned c, int x, int y, NotebookInk style)
{
    if (c < 39 || c > 122 || x < 0 || y < 0 || x+12 > 320 || y+16 > 240) return;
    for (int v = 4*y/5; v < (4*(y+16)+4)/5; v++) {
        int sy = (2*v+1)*5/8-y;
        if ((unsigned)sy >= 16) continue;
        for (int u = 4*x/5; u < (4*(x+12)+4)/5; u++) {
            int sx = (2*u+1)*5/8-x;
            if ((unsigned)sx >= 12) continue;
            unsigned ink = (a->type.glyphs[c-39][sy][sx/2] >> (4*(sx&1))) & 15;
            if (!ink) continue;
            unsigned color = a->type.ink[ink], level = color & 31;
            if (style == SelectedInk) color = level;
            if (style == GoldInk) color = RGB15(level, 3*level/4, level/4);
            screen[v*256+u] = BIT(15) | color;
        }
    }
}

static void text(const Art *a, uint16_t *screen, const char *s, int x, int y, NotebookInk style)
{
    for (; *s; s++) {
        glyph(a, screen, (unsigned char)*s, x, y, style);
        x += advance(a, (unsigned char)*s);
    }
}

static unsigned input(void)
{
    swiWaitForVBlank();
    musicUpdate(true);
    scanKeys();
    return keysDown();
}

static void showIntro(const Art *a, uint16_t *screen)
{
    int width = 0, longest = 0, y = 196;
    for (const char *s = a->intro; *s; s++) {
        if (*s == '\n') {
            width = 0;
            y -= 16;
        } else {
            width += advance(a, (unsigned char)*s);
            if (width > longest) longest = width;
        }
    }
    int left = 160-longest/2, x = left;
    const char *s = a->intro;
    bool reveal = false;
    for (;;) {
        unsigned keys = input();
        if (!*s && (keys & (KEY_A|KEY_B))) break;
        reveal |= (keys & (KEY_A|KEY_B)) != 0;
        while (*s) {
            unsigned c = (unsigned char)*s++;
            if (c == '\n') { y += 16; x = left; continue; }
            glyph(a, screen, c, x, y, NormalInk);
            x += advance(a, c);
            if (!reveal && c != ' ') break;
        }
    }
}

static ARM_CODE void page(const Art *a, uint16_t *screen)
{
    // The bitmap base is word-aligned. Set the opaque bit on both pixels.
    volatile uint32_t *out = (volatile uint32_t *)screen;
    for (unsigned i = 0; i < sizeof a->image; i += 2) {
        uint32_t left = a->colors[a->image[i]];
        uint32_t right = a->colors[a->image[i+1]];
        *out++ = left | (right << 16) | 0x80008000u;
    }
}

typedef enum { Browse, Confirm, WriteError, Saved } MenuState;

// Mirror the five visible notebook lines on the touch screen. Page controls
// keep all eleven slots reachable without requiring directional input.
enum { LoadRow = 30, LoadFooter = 5*LoadRow };
static void loadControls(MenuScreen *screen, unsigned top, unsigned count)
{
    if (top) menuCenter(screen, 42, 166, MenuWhite, "Earlier");
    menuCenter(screen, 128, 166, MenuWhite, "Back");
    if (top+5 < count) menuCenter(screen, 214, 166, MenuWhite, "Later");
    menuPresent(screen);
}

static unsigned loadTouch(unsigned *cursor, unsigned top, unsigned count)
{
    touchPosition touch;
    touchRead(&touch);
    if (touch.py < LoadFooter) {
        unsigned index = top+touch.py/LoadRow;
        if (index >= count) return 0;
        *cursor = index;
        return KEY_A;
    }
    if (touch.px < 86) *cursor = top >= 5 ? top-5 : *cursor;
    else if (touch.px >= 170) *cursor = top+5 < count ? top+5 : *cursor;
    else return KEY_B;
    return 0;
}

NotebookResult notebookMenu(const char *dir, bool loading, int preferred, GameState *point)
{
    GameState slots[SaveSlots];
    SlotState states[SaveSlots];
    unsigned entries[SaveSlots], n = 0, empty = SaveSlots, cursor = 0;
    for (unsigned i = 0; i < SaveSlots; i++) {
        states[i] = checkpointRead(dir, i, &slots[i]);
        if (states[i] == SlotEmpty) {
            if (empty == SaveSlots) empty = i;
        } else if (states[i] != SlotUnavailable || !loading) {
            entries[n++] = i;
        }
    }
    if (!loading && empty != SaveSlots) entries[n++] = empty;
    if (loading && preferred >= 0)
        for (unsigned i = 0; i < n; i++)
            if (entries[i] == (unsigned)preferred) cursor = i;
    if (!n) return NotebookClosed;
    Art *a = readArt(dir);
    if (!a) return NotebookMissingArt;
    MenuScreen *controls = loading ? menuOpen(dir, -1) : NULL;
    if (loading && !controls) { free(a); return NotebookMissingArt; }
    // The 16-bit page occupies 96 KiB of bank A. Its last 32 KiB overlap
    // the field brightness mask. Hide it and rebuild it on the next field draw.
    lightingScreen(false);
    int bg = bgInitHidden(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    bgSetPriority(bg, 0);
    uint16_t *screen = bgGetGfxPtr(bg);
    if (!loading && point->room == Infirmary && !(point->flags & NotebookRead)) {
        dmaFillHalfWords(0, screen, 256*192*2);
        bgShow(bg);
        showIntro(a, screen);
        point->flags |= NotebookRead;
    }
    bgHide(0);
    NotebookResult result = NotebookClosed;
    MenuState state = Browse;
    bool draw = true, yes = false;
    for (;;) {
        unsigned slot = entries[cursor];
        unsigned top = loading ? cursor/5*5 : cursor > 4 ? cursor-4 : 0;
        if (draw) {
            page(a, screen);
            text(a, screen, loading ? "Load" : "Save", 24, 16, NormalInk);
            if (controls) memset(controls->pixels, 0, sizeof controls->pixels);
            for (unsigned i = top; i < n && i < top+5; i++) {
                unsigned id = entries[i];
                char line[32];
                if (states[id] == SlotReady)
                    snprintf(line, sizeof line, "%u  %s", id+1,
                             gameIsClearSave(&slots[id]) ? "Next Fear" :
                             slots[id].room == BridgeControl ? "Orridge Bridge" :
                             slots[id].room == BalkanChurch ? "Balkan Church" :
                             slots[id].room == GordonHouse ? "Gordon house" : "Infirmary");
                else snprintf(line, sizeof line, "%s", states[id] == SlotEmpty ? "New save" :
                              states[id] == SlotObsolete ? "Old save version" :
                              states[id] == SlotDamaged ? "Damaged data" : "Card unavailable");
                bool unlocked = states[id] == SlotReady && slots[id].completion.clears;
                if (controls) {
                    int y = (i-top)*LoadRow;
                    if (i == cursor) menuGradientBar(controls, 20, y+2, 216, LoadRow-4);
                    menuText(controls, 28, y+9, MenuWhite, line);
                }
                text(a, screen, line, 26, 53+20*(i-top),
                     i == cursor ? SelectedInk : unlocked ? GoldInk : NormalInk);
            }
            if (states[slot] == SlotReady) {
                char info[40];
                snprintf(info, sizeof info, "Save %lu", (unsigned long)slots[slot].saves);
                text(a, screen, info, 200, 54, NormalInk);
                unsigned seconds = (uint64_t)slots[slot].ticks*16683/1000000;
                snprintf(info, sizeof info, "%u:%02u:%02u", seconds/3600, seconds/60%60, seconds%60);
                text(a, screen, info, 200, 76, NormalInk);
                snprintf(info, sizeof info, "Shoot %u", slots[slot].kills.shooting);
                text(a, screen, info, 200, 98, NormalInk);
                snprintf(info, sizeof info, "Fight %u", slots[slot].kills.fighting);
                text(a, screen, info, 200, 120, NormalInk);
                if (slots[slot].completion.clears) {
                    snprintf(info, sizeof info, "Clear %u", slots[slot].completion.clears);
                    text(a, screen, info, 200, 142, NormalInk);
                }
            }
            if (state == Confirm) {
                text(a, screen, states[slot] == SlotEmpty ? "Create new save?" : "Overwrite this save?",
                     20, 174, NormalInk);
                text(a, screen, "Yes", 72, 197, yes ? SelectedInk : NormalInk);
                text(a, screen, "No", 166, 197, yes ? NormalInk : SelectedInk);
            } else {
                const char *hint = state == WriteError ? "Unable to save" : state == Saved ? "Saved" :
                                   loading ? "A Load   B Return" : "A Save   B Return";
                text(a, screen, hint, 20, 195, NormalInk);
            }
            bgShow(bg);
            if (controls) loadControls(controls, top, n);
            draw = false;
        }
        unsigned keys = input();
        if (!keys) continue;
        draw = true;
        if (controls && (keys & KEY_TOUCH)) {
            keys = loadTouch(&cursor, top, n);
            slot = entries[cursor];
        }
        if (state == WriteError || state == Saved) {
            if (keys & KEY_B) break;
            if (keys & KEY_A) state = Browse;
            continue;
        }
        if (state == Confirm) {
            if (keys & (KEY_LEFT|KEY_RIGHT)) yes = !yes;
            if (keys & KEY_B || ((keys & KEY_A) && !yes)) { state = Browse; continue; }
            if (!(keys & KEY_A)) continue;
        } else {
            if (keys & KEY_B) break;
            if ((keys & KEY_UP) && cursor) cursor--;
            if ((keys & KEY_DOWN) && cursor+1 < n) cursor++;
            if (slot != entries[cursor] || !(keys & KEY_A)) continue;
            if (states[slot] == SlotUnavailable || (loading && states[slot] != SlotReady)) continue;
            if (loading) {
                *point = slots[slot];
                result = NotebookLoaded;
                break;
            }
            state = Confirm;
            yes = states[slot] == SlotEmpty;
            continue;
        }
        GameState next = *point;
        if (!gameIsClearSave(&next) && next.saves != UINT32_MAX) next.saves++;
        if (!checkpointWrite(dir, slot, &next)) { state = WriteError; continue; }
        *point = slots[slot] = next;
        states[slot] = SlotReady;
        if (slot == empty) {
            for (empty = 0; empty < SaveSlots && states[empty] != SlotEmpty; empty++) {}
            if (empty < SaveSlots) entries[n++] = empty;
        }
        state = Saved;
    }
    bgInitHidden(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    bgSetPriority(bg, 0);
    if (controls) menuClose(controls);
    free(a);
    return result;
}
