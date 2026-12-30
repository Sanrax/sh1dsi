// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 PaperMap_DrawScaled, PaperMap_ExpandingBoxesDraw and func_80068E0C.
// Copyright (C) 2026 shdecompilations. DSi bitmap and ink lookup adaptation.
#include <nds.h>
#include <stdlib.h>
#include "map_scene.h"

typedef struct {
    MapArt art;
    uint16_t base[192][256];
    uint16_t column[256], row[192];
    MapViewport view;
    MapMark mark;
    bool shown, stamped, boxes;
    unsigned shade;
} SceneMap;

static SceneMap *sheet;

void mapSceneRelease(void)
{
    if (!sheet) return;
    if (sheet->shown) {
        bgHide(3);
        bgInitHidden(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
        bgSetPriority(3, 0);
    }
    free(sheet);
    sheet = NULL;
}

bool mapSceneLoad(FILE *file, PaperPage page, const GameState *state, unsigned mark)
{
    MapLayout layout;
    if (sheet || page >= PaperLimit || !mapLayoutRead(file, &layout)) return false;
    sheet = calloc(1, sizeof *sheet);
    if (!sheet) return false;
    if (mapReadSheet(file, &layout.pages[page], state, &sheet->art)) {
        for (unsigned i = 0; i < sheet->art.count; i++) {
            if (sheet->art.pending[i].flag != mark) continue;
            sheet->mark = sheet->art.pending[i];
            return true;
        }
    }
    mapSceneRelease();
    return false;
}

static int blend(int from, int to, int t)
{
    return ((from*(4096-t)) >> 12) + ((to*t) >> 12);
}

static void frames(uint16_t *dst, MapBox target, int progress)
{
    // Reverse submission order lets the first (brightest) line win.
    for (int i = 4; i >= 0; i--) {
        int t = progress > 0 ? 2*(progress-i*2048/5) : -progress;
        t = t < 0 ? 0 : t > 4096 ? 4096 : t;
        int x = blend(-160, target.x, t), y = blend(-224, target.y, t);
        int right = (160+x+blend(319, target.width, t))*256/320;
        int bottom = (240+y+blend(447, target.height, t))*192/480;
        int left = (160+x)*256/320, top = (240+y)*192/480;
        if (left < 0 || right >= 256 || top < 0 || bottom >= 192) continue;
        uint16_t blue = BIT(15) | RGB15(0, 0, (128-i*64/5)>>3);
        for (int u = left; u <= right; u++) dst[top*256+u] = dst[bottom*256+u] = blue;
        for (int v = top; v <= bottom; v++) dst[v*256+left] = dst[v*256+right] = blue;
    }
}

static void scaleSheet(MapViewport view)
{
    sheet->view = view;
    // Pixel centers on the converted 320x336 sheet. Q12 division stays
    // outside the inner loop, including during the 64-step zoom.
    for (int x = 0; x < 256; x++)
        sheet->column[x] = view.x + ((2*x+1)*5*view.scale >> 15);
    for (int y = 0; y < 192; y++) {
        int row = (view.y*7*32768/5+(2*y+1)*7*view.scale) >> 15;
        sheet->row[y] = row;
        const uint8_t *src = sheet->art.pixels[row];
        for (int x = 0; x < 256; x++) {
            unsigned index = src[sheet->column[x]];
            sheet->base[y][x] = BIT(15) | sheet->art.palette[index < MapColors ? index : 0];
        }
    }
}

// The marking is last, after the camera has stopped. Stamp only the
// temporary sheet. Story bits are committed by the event on return.
static void fadeMark(uint16_t *dst, unsigned shade)
{
    MapMark *mark = &sheet->mark;
    if (!sheet->stamped) {
        mapStamp(&sheet->art, mark);
        sheet->stamped = true;
    }
    int left = 160+2*mark->x, top = 240+2*mark->y;
    for (int y = 0; y < 192; y++) {
        int row = sheet->row[y];
        if ((unsigned)((2*row+1)*240/MapRows-top) >= mark->h) continue;
        for (int x = 0; x < 256; x++) {
            int col = sheet->column[x];
            if ((unsigned)(col-left) >= mark->w) continue;
            unsigned index = sheet->art.pixels[row][col];
            if (index >= MapColors) continue;
            unsigned ink = sheet->art.palette[index], base = sheet->base[y][x], color = BIT(15);
            for (unsigned s = 0; s <= 10; s += 5)
                color |= ((((base>>s)&31)*(128-shade) + ((ink>>s)&31)*shade)>>7)<<s;
            dst[y*256+x] = color;
        }
    }
    sheet->shade = shade;
}

void mapSceneDraw(int bg, MapViewport view, const MapBox *target, int progress, unsigned shade)
{
    if (!sheet || view.x < 0 || view.y < 0 || view.scale <= 0 || view.scale > 4096 ||
        view.x*4096 > 320*(4096-view.scale) || view.y*4096 > 240*(4096-view.scale)) return;
    if (!sheet->shown) {
        // Only Bank A. The streamed field still owns Bank D.
        bgHide(bg);
        bgHide(0);
        bgInitHidden(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
        bgSetPriority(bg, 0);
    }
    bool changed = view.x != sheet->view.x || view.y != sheet->view.y || view.scale != sheet->view.scale;
    if (changed) scaleSheet(view);
    uint16_t *dst = bgGetGfxPtr(bg);
    if (changed || sheet->boxes) {
        DC_FlushRange(sheet->base, sizeof sheet->base);
        dmaCopyWords(3, sheet->base, dst, sizeof sheet->base);
    }
    sheet->boxes = target != NULL;
    if (target) frames(dst, *target, progress);
    if (shade != sheet->shade) fadeMark(dst, shade > 128 ? 128 : shade);
    if (!sheet->shown) bgShow(bg);
    sheet->shown = true;
}

// MAP2_S00 uses the same expanding frames and zoom for the Cafe and
// sketchbook. The destination is the top left of a half-size viewport.
void mapSceneZoom(int bg, int x, int y, unsigned age, unsigned shade)
{
    int remaining = age <= 128 ? 4096 : age < 192 ? (192-age)*64 : 0;
    MapViewport view = {x-((remaining*x)>>12), y-((remaining*y)>>12), 2048+(remaining>>1)};
    MapBox box;
    int progress = 0;
    if (age <= 128) {
        box = (MapBox){x-160, 2*y-224, 159, 223};
        progress = 32*age;
    } else if (remaining) {
        box = (MapBox){2*x-160, 4*y-224, 0, 0};
        progress = -4096*remaining/(4096+remaining);
    }
    mapSceneDraw(bg, view, progress ? &box : NULL, progress, shade);
}
