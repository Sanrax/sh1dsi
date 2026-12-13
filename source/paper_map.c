// SPDX-License-Identifier: GPL-3.0-only
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "paper_map.h"
#include "map_layout.h"
#include "field_controls.h"
#include "menu_screen.h"
#include "options.h"

enum { Left = 16, Width = 224, Height = 168 };
typedef struct {
    uint16_t palette[MenuWhite];
    uint8_t pixels[2*Height][320];
} MapArt;
_Static_assert(sizeof(MapArt) == 107904, "map sheet layout");

typedef struct { int x, y; } Point;
typedef struct {
    unsigned page;
    Point scroll;
    bool zoom;
} View;

static int edge(Point a, Point b, int x, int y)
{
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}

static void drawMarker(MenuScreen *screen, const View *view, MapPosition marker)
{
    int scale = view->zoom ? 2 : 1;
    int x0 = Left+marker.x*Width*scale/320-view->scroll.x;
    int y0 = marker.y*Height*scale/240-view->scroll.y;
    int s = sinLerp(marker.yaw*8), c = cosLerp(marker.yaw*8);
    const int offset[3][2] = {{6*s,-6*c}, {4*c-6*s,4*s+6*c}, {-4*c-6*s,-4*s+6*c}};
    Point v[3];
    for (unsigned i = 0; i < 3; i++)
        v[i] = (Point){x0+(offset[i][0]>>12), y0+(offset[i][1]>>12)};
    screen->palette[MenuCustom] = RGB15(2,2,2);
    screen->palette[MenuCustom+1] = RGB15(0,28,24);
    for (int y = y0-8; y <= y0+8; y++) {
        if ((unsigned)y >= Height) continue;
        for (int x = x0-8; x <= x0+8; x++) {
            if ((unsigned)(x-Left) >= Width) continue;
            int a = edge(v[0], v[1], x, y), b = edge(v[1], v[2], x, y), c = edge(v[2], v[0], x, y);
            if (a >= 0 && b >= 0 && c >= 0)
                screen->pixels[y*256+x] = MenuCustom+(a > 4 && b > 4 && c > 4);
        }
    }
}

static int bound(int n, int limit)
{
    return n < 0 ? 0 : n > limit ? limit : n;
}

static Point center(const MapPosition *marker)
{
    if (!marker) return (Point){Width/2, Height/2};
    return (Point){bound(marker->x*2*Width/320-Width/2, Width),
                   bound(marker->y*2*Height/240-Height/2, Height)};
}

static void drawSheet(MenuScreen *screen, const MapArt *art, const View *view)
{
    uint16_t columns[Width];
    int width = view->zoom ? 2*Width : Width;
    for (int x = 0; x < Width; x++)
        columns[x] = (2*(x+view->scroll.x)+1)*160/width;
    for (int y = 0; y < Height; y++) {
        const uint8_t *row = art->pixels[view->zoom ? y+view->scroll.y : 2*y+1];
        uint8_t *out = screen->pixels+256*y+Left;
        for (int x = 0; x < Width; x++) out[x] = row[columns[x]];
    }
}

static void footer(MenuScreen *screen, const View *view, const PageInfo *page, unsigned below, unsigned above)
{
    menuGradientBar(screen, 0, Height, 62, 24);
    menuGradientBar(screen, 64, Height, 58, 24);
    menuGradientBar(screen, 124, Height, 74, 24);
    menuGradientBar(screen, 200, Height, 56, 24);
    menuCenter(screen, 31, 174, MenuWhite, "Status");
    menuCenter(screen, 93, 174, MenuWhite, view->zoom ? "Full" : "Zoom");
    menuCenter(screen, 161, 174, MenuWhite, page->label);
    if (below) menuCenter(screen, 133, 174, MenuWhite, "<");
    if (above) menuCenter(screen, 188, 174, MenuWhite, ">");
    menuCenter(screen, 228, 174, MenuWhite, "Exit");
}

static MapResult browse(FILE *file, const MapLayout *layout, const GameState *pose, MenuScreen *screen)
{
    unsigned current = mapRoomPage(pose->room), drawn = 0;
    uint32_t flags = pose->paperMapFlags;
    if (!mapOwned(layout, flags, current)) {
        menuCenter(screen, 128, 78, MenuWhite, "I don't have a map for this area.");
        menuCenter(screen, 128, 174, MenuWhite, "Back");
        menuPresent(screen);
        do {
            swiWaitForVBlank();
            scanKeys();
        } while (!(fieldKeys(keysDown(), optionsCurrent()) & (KEY_A|KEY_B|KEY_X|KEY_TOUCH)));
        return MapBack;
    }
    MapArt *art = malloc(sizeof *art);
    if (!art) return MapFailed;
    menuCyan(screen);
    View view = {.page = current};
    MapPosition marker;
    bool projected = mapProject(layout, pose, &marker);
    MapResult result = MapBack;
    touchPosition previous = {0};
    bool dirty = true, dragging = false;
    for (;;) {
        const PageInfo *page = &layout->pages[view.page];
        unsigned above = mapOwned(layout, flags, page->above) ? page->above : 0;
        unsigned below = mapOwned(layout, flags, page->below) ? page->below : 0;
        const MapPosition *pin = projected && current == view.page ? &marker : NULL;
        if (view.page != drawn) {
            long offset = sizeof *layout+(page->sheet-1)*sizeof *art;
            if (fseek(file, offset, SEEK_SET) || fread(art, sizeof *art, 1, file) != 1) {
                result = MapFailed;
                break;
            }
            memcpy(screen->palette, art->palette, sizeof art->palette);
            drawn = view.page;
            if (view.zoom) view.scroll = center(pin);
            dirty = true;
        }
        if (dirty) {
            drawSheet(screen, art, &view);
            if (pin) drawMarker(screen, &view, *pin);
            footer(screen, &view, page, below, above);
            menuPresent(screen);
            dirty = false;
        } else swiWaitForVBlank();
        scanKeys();
        unsigned down = keysDown(), held = keysHeld();
        if (fieldKeys(down, optionsCurrent()) & (KEY_X|KEY_B)) break;
        if (down & KEY_Y) { result = MapStatus; break; }
        int dx = 4*(!!(held & KEY_RIGHT)-!!(held & KEY_LEFT));
        int dy = 4*(!!(held & KEY_DOWN)-!!(held & KEY_UP));
        if (held & KEY_TOUCH) {
            touchPosition touch;
            touchRead(&touch);
            if (down & KEY_TOUCH) {
                dragging = touch.py < Height;
                if (!dragging) {
                    if (touch.px < 63) { result = MapStatus; break; }
                    if (touch.px < 123) down |= KEY_A;
                    else if (touch.px < 199) down |= touch.px < 161 ? KEY_L : KEY_R;
                    else { result = MapExit; break; }
                }
            } else if (dragging) {
                dx = previous.px-touch.px;
                dy = previous.py-touch.py;
            }
            previous = touch;
        } else dragging = false;
        if (above && (down & (KEY_R | (view.zoom ? 0 : KEY_UP)))) view.page = above;
        else if (below && (down & (KEY_L | (view.zoom ? 0 : KEY_DOWN)))) view.page = below;
        else if (down & KEY_A) {
            view.zoom = !view.zoom;
            view.scroll = view.zoom ? center(pin) : (Point){0};
            dirty = true;
        } else if (view.zoom) {
            Point next = {bound(view.scroll.x+dx, Width), bound(view.scroll.y+dy, Height)};
            dirty = next.x != view.scroll.x || next.y != view.scroll.y;
            view.scroll = next;
        }
    }
    free(art);
    return result;
}

MapResult paperMapShow(FILE *file, const char *dir, const GameState *pose)
{
    MapLayout layout;
    if (!mapLayoutRead(file, &layout)) return MapFailed;
    MenuScreen *screen = menuOpen(dir, -1);
    if (!screen) return MapFailed;
    MapResult result = browse(file, &layout, pose, screen);
    menuClose(screen);
    return result;
}
