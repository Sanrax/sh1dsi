// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 func_80068E0C. Copyright (C) 2026 shdecompilations.
#include <stddef.h>
#include "map_layout.h"
#include "map_discovery.h"

enum { SheetBytes = offsetof(MapArt, pending) };
_Static_assert(SheetBytes == 110976 && sizeof(MapMark) == 8, "paper map art");

static void stamp(MapArt *art, const MapMark *mark)
{
    int left = 160+2*mark->x, top = 240+2*mark->y;
    // The original 320x480 sheet and the atlas use interlaced coordinates.
    // Sample the same scanlines as the converter before zoom or panning.
    for (int row = top > 0 ? top*MapRows/480 : 0; row < MapRows; row++) {
        int y = (2*row+1)*240/MapRows-top;
        if (y >= mark->h) break;
        if (y < 0) continue;
        const uint8_t *src = art->atlas[mark->v+y];
        for (int x = 0; x < mark->w; x++) {
            if ((unsigned)(left+x) >= MapColumns) continue;
            unsigned u = mark->u+x;
            unsigned ink = (src[u/2] >> (4*(u&1))) & 15;
            uint8_t *pixel = &art->pixels[row][left+x];
            if (ink && *pixel < MapColors) *pixel = art->ink[*pixel][ink];
        }
    }
}

// Only inspect unrecorded marks. Once drawn, a mark stays on the sheet
// until a room change or a new map session reloads the original paper.
bool mapApplyMarks(MapArt *art, const GameState *state)
{
    unsigned remaining = 0;
    for (unsigned i = 0; i < art->count; i++) {
        const MapMark *mark = &art->pending[i];
        if (gameEvent(state, mark->flag)) stamp(art, mark);
        else {
            if (remaining != i) art->pending[remaining] = *mark;
            remaining++;
        }
    }
    bool changed = remaining != art->count;
    art->count = remaining;
    return changed;
}

bool mapReadSheet(FILE *file, const PageInfo *page, const GameState *pose, MapArt *art)
{
    struct { uint32_t atlas, count; } header;
    if (!page->sheet || page->sheet >= PaperLimit ||
        fseek(file, sizeof(MapLayout)+(page->sheet-1)*SheetBytes, SEEK_SET) ||
        fread(art, SheetBytes, 1, file) != 1 || fseek(file, page->marks, SEEK_SET) ||
        fread(&header, sizeof header, 1, file) != 1 || header.count > MaxMarks ||
        fread(art->pending, sizeof(MapMark), header.count, file) != header.count ||
        fseek(file, header.atlas, SEEK_SET) || fread(art->atlas, sizeof art->atlas, 1, file) != 1) return false;
    art->count = header.count;
    for (unsigned i = 0; i < art->count; i++) {
        const MapMark *mark = &art->pending[i];
        if (!mapMarkValid(mark->flag) || !mark->w || !mark->h ||
            mark->u+mark->w > AtlasWidth || mark->v+mark->h > AtlasRows) return false;
    }
    // PS1 ordering tables draw the last submitted sprite first.
    for (unsigned i = 0; i < art->count/2; i++) {
        MapMark temp = art->pending[i];
        art->pending[i] = art->pending[art->count-1-i];
        art->pending[art->count-1-i] = temp;
    }
    mapApplyMarks(art, pose);
    return true;
}
