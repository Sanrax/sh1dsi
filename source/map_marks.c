// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 func_80068E0C. Copyright (C) 2026 shdecompilations.
#include <stdlib.h>
#include "map_layout.h"
#include "map_discovery.h"

enum { AtlasWidth = 128, AtlasRows = 256, MaxMarks = 68 };
typedef uint8_t InkAtlas[AtlasRows][AtlasWidth/2];
typedef struct {
    uint16_t flag;
    int8_t x, y;
    uint8_t u, v, w, h;
} Mark;

_Static_assert(sizeof(MapArt) == 110976 && sizeof(Mark) == 8, "paper map art");

static void stamp(MapArt *art, const InkAtlas *atlas, const Mark *mark)
{
    int left = 160+2*mark->x, top = 240+2*mark->y;
    // The original 320x480 sheet and the atlas use interlaced coordinates.
    // Sample the same scanlines as the converter before zoom or panning.
    for (int row = top > 0 ? top*MapRows/480 : 0; row < MapRows; row++) {
        int y = (2*row+1)*240/MapRows-top;
        if (y >= mark->h) break;
        if (y < 0) continue;
        const uint8_t *src = (*atlas)[mark->v+y];
        for (int x = 0; x < mark->w; x++) {
            if ((unsigned)(left+x) >= MapColumns) continue;
            unsigned u = mark->u+x;
            unsigned ink = (src[u/2] >> (4*(u&1))) & 15;
            uint8_t *pixel = &art->pixels[row][left+x];
            if (ink && *pixel < MapColors) *pixel = art->ink[*pixel][ink];
        }
    }
}

bool mapReadSheet(FILE *file, const PageInfo *page, const GameState *pose, MapArt *art)
{
    struct { uint32_t atlas, count; } header;
    Mark marks[MaxMarks];
    if (!page->sheet || page->sheet >= PaperLimit ||
        fseek(file, sizeof(MapLayout)+(page->sheet-1)*sizeof *art, SEEK_SET) ||
        fread(art, sizeof *art, 1, file) != 1 || fseek(file, page->marks, SEEK_SET) ||
        fread(&header, sizeof header, 1, file) != 1 || header.count > MaxMarks ||
        fread(marks, sizeof *marks, header.count, file) != header.count) return false;
    unsigned active = 0;
    for (unsigned i = 0; i < header.count; i++) {
        Mark mark = marks[i];
        if (!mapMarkValid(mark.flag) || !mark.w || !mark.h ||
            mark.u+mark.w > AtlasWidth || mark.v+mark.h > AtlasRows) return false;
        if (gameEvent(pose, mark.flag)) marks[active++] = mark;
    }
    if (!active) return true;
    InkAtlas *atlas = malloc(sizeof *atlas);
    bool ok = atlas && !fseek(file, header.atlas, SEEK_SET) && fread(atlas, sizeof *atlas, 1, file) == 1;
    if (ok) {
        // PS1 ordering tables draw the last submitted sprite first.
        while (active) stamp(art, atlas, &marks[--active]);
    }
    free(atlas);
    return ok;
}
