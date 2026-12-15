// SPDX-License-Identifier: GPL-3.0-only
#include "music.h"
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "paper_map.h"
#include "map_layout.h"
#include "field_controls.h"
#include "menu_screen.h"
#include "options.h"

enum { Left = 16, Width = 224, Height = 168 };
_Static_assert((int)MapColors == MenuWhite && MapRows == 2*Height, "map display layout");

typedef struct { int x, y; } Point;
typedef struct {
    unsigned page;
    Point scroll;
    bool zoom;
} View;

static struct {
    MenuScreen *screen;
    MapArt *art;
    MapLayout layout;
    MapPosition marker;
    bool projected;
} live;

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

static void drawRows(MenuScreen *screen, const MapArt *art, const View *view, int first, int end)
{
    uint16_t columns[Width];
    for (int x = 0; x < Width; x++)
        columns[x] = (2*(x+view->scroll.x)+1)*5/(view->zoom ? 14 : 7);
    for (int y = first; y < end; y++) {
        const uint8_t *row = art->pixels[view->zoom ? y+view->scroll.y : 2*y+1];
        uint8_t *out = screen->pixels+256*y+Left;
        for (int x = 0; x < Width; x++) out[x] = row[columns[x]];
    }
}

static void footer(MenuScreen *screen, const View *view, const PageInfo *page, unsigned below, unsigned above)
{
    menuGradientBar(screen, 0, Height, 51, 24);
    menuGradientBar(screen, 53, Height, 47, 24);
    menuGradientBar(screen, 102, Height, 68, 24);
    menuGradientBar(screen, 172, Height, 40, 24);
    menuGradientBar(screen, 214, Height, 42, 24);
    menuCenter(screen, 25, 174, MenuWhite, "Status");
    menuCenter(screen, 76, 174, MenuWhite, view->zoom ? "Full" : "Zoom");
    menuCenter(screen, 136, 174, MenuWhite, page->label);
    if (below) menuCenter(screen, 111, 174, MenuWhite, "<");
    if (above) menuCenter(screen, 161, 174, MenuWhite, ">");
    menuCenter(screen, 192, 174, MenuWhite, "Live");
    menuCenter(screen, 235, 174, MenuWhite, "Exit");
}

bool paperMapActive(void) { return live.screen != NULL; }

void paperMapClose(void)
{
    if (!live.screen) return;
    menuClose(live.screen);
    free(live.art);
    live.screen = NULL;
    live.art = NULL;
}

MapResult paperMapInput(unsigned down)
{
    if (down & KEY_X) return MapBack;
    if (down & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        if (touch.py < Height) return MapBack;
        if (touch.px < 85) return MapStatus;
        if (touch.px < 171) return MapExit;
        return MapBack;
    }
    return MapLive;
}

static void startLive(MenuScreen *screen, MapArt *art, const MapLayout *layout, const GameState *pose)
{
    live.screen = screen;
    live.art = art;
    live.layout = *layout;
    live.projected = mapProject(layout, pose, &live.marker);
    memset(screen->pixels+256*Height, 0, 256*(192-Height));
    memcpy(screen->palette, art->palette, sizeof art->palette);
    drawRows(screen, art, &(View){0}, 0, Height);
    if (live.projected) drawMarker(screen, &(View){0}, live.marker);
    menuGradientBar(screen, 0, Height, 84, 24);
    menuGradientBar(screen, 86, Height, 84, 24);
    menuGradientBar(screen, 172, Height, 84, 24);
    menuCenter(screen, 42, 174, MenuWhite, "Status");
    menuCenter(screen, 128, 174, MenuWhite, "Live Off");
    menuCenter(screen, 214, 174, MenuWhite, "Map");
    menuPresent(screen);
}

// Called during the field loop's existing VBlank. No file reads, new
// allocations or additional VBlank waits while following the player.
void paperMapTrack(const GameState *pose)
{
    MapPosition marker = {0};
    bool projected = mapProject(&live.layout, pose, &marker);
    bool changed = mapApplyMarks(live.art, pose);
    if (!changed && projected == live.projected && (!projected ||
        (marker.x == live.marker.x && marker.y == live.marker.y && marker.yaw == live.marker.yaw))) return;
    int first = 0, end = Height;
    if (!changed) {
        int oldY = (live.projected ? live.marker.y : marker.y)*Height/240;
        int newY = projected ? marker.y*Height/240 : oldY;
        first = bound((oldY < newY ? oldY : newY)-8, Height);
        end = bound((oldY > newY ? oldY : newY)+9, Height);
    }
    MenuScreen *screen = live.screen;
    drawRows(screen, live.art, &(View){0}, first, end);
    if (projected) drawMarker(screen, &(View){0}, marker);
    unsigned offset = 256*first, size = 256*(end-first);
    DC_FlushRange(screen->pixels+offset, size);
    dmaCopyWords(3, screen->pixels+offset, (uint8_t *)bgGetGfxPtr(screen->bg)+offset, size);
    live.marker = marker;
    live.projected = projected;
}

static MapResult browse(FILE *file, const MapLayout *layout, const GameState *pose, MenuScreen *screen, bool resumeLive)
{
    unsigned current = mapRoomPage(pose->room), drawn = 0;
    uint32_t flags = pose->paperMapFlags;
    if (!mapOwned(layout, flags, current)) {
        if (resumeLive) return MapExit;
        menuCenter(screen, 128, 78, MenuWhite, "I don't have a map for this area.");
        menuCenter(screen, 128, 174, MenuWhite, "Back");
        menuPresent(screen);
        do {
            swiWaitForVBlank();
            musicUpdate(true);
            scanKeys();
        } while (!(fieldKeys(keysDown(), optionsCurrent()) & (KEY_A|KEY_B|KEY_X|KEY_TOUCH)));
        return MapBack;
    }
    MapArt *art = malloc(sizeof *art);
    if (!art) return MapFailed;
    menuCyan(screen);
    screen->palette[MenuCustom] = RGB15(2,2,2);
    screen->palette[MenuCustom+1] = RGB15(0,28,24);
    View view = {.page = current};
    MapPosition marker;
    bool projected = mapProject(layout, pose, &marker);
    MapResult result = resumeLive ? MapLive : MapBack;
    touchPosition previous = {0};
    bool dirty = true, dragging = false;
    while (result == MapBack) {
        const PageInfo *page = &layout->pages[view.page];
        unsigned above = mapOwned(layout, flags, page->above) ? page->above : 0;
        unsigned below = mapOwned(layout, flags, page->below) ? page->below : 0;
        const MapPosition *pin = projected && current == view.page ? &marker : NULL;
        if (view.page != drawn) {
            if (!mapReadSheet(file, page, pose, art)) {
                result = MapFailed;
                break;
            }
            memcpy(screen->palette, art->palette, sizeof art->palette);
            drawn = view.page;
            if (view.zoom) view.scroll = center(pin);
            dirty = true;
        }
        if (dirty) {
            drawRows(screen, art, &view, 0, Height);
            if (pin) drawMarker(screen, &view, *pin);
            footer(screen, &view, page, below, above);
            menuPresent(screen);
            dirty = false;
        } else swiWaitForVBlank();
        musicUpdate(true);
        scanKeys();
        unsigned down = keysDown(), held = keysHeld();
        if (fieldKeys(down, optionsCurrent()) & (KEY_X|KEY_B)) break;
        if (down & KEY_START) { result = MapLive; break; }
        if (down & KEY_Y) { result = MapStatus; break; }
        int dx = 4*(!!(held & KEY_RIGHT)-!!(held & KEY_LEFT));
        int dy = 4*(!!(held & KEY_DOWN)-!!(held & KEY_UP));
        if (held & KEY_TOUCH) {
            touchPosition touch;
            touchRead(&touch);
            if (down & KEY_TOUCH) {
                dragging = touch.py < Height;
                if (!dragging) {
                    if (touch.px < 52) { result = MapStatus; break; }
                    if (touch.px < 101) down |= KEY_A;
                    else if (touch.px < 171) down |= touch.px < 136 ? KEY_L : KEY_R;
                    else if (touch.px < 213) { result = MapLive; break; }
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
    if (result == MapLive) {
        if (drawn == current || mapReadSheet(file, &layout->pages[current], pose, art)) {
            startLive(screen, art, layout, pose);
            return result;
        }
        result = MapFailed;
    }
    free(art);
    return result;
}

MapResult paperMapShow(FILE *file, const char *dir, const GameState *pose, bool resumeLive)
{
    MapLayout layout;
    if (!mapLayoutRead(file, &layout)) return MapFailed;
    MenuScreen *screen = menuOpen(dir, -1);
    if (!screen) return MapFailed;
    MapResult result = browse(file, &layout, pose, screen, resumeLive);
    if (result != MapLive) menuClose(screen);
    return result;
}
