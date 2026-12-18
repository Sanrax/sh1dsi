// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 Event_PaperMapTake and func_80067914.
// Copyright (C) 2026 shdecompilations
#include "map_layout.h"
#include "room_catalog.h"

_Static_assert(sizeof(MapLayout) == 408, "paper map layout");
enum { Cell = 40*4096 };

typedef struct {
    int8_t x, z, u, v;
} FixedCell;

typedef struct {
    PaperPage page;
    int originU, originV, divisor;
    int firstX, firstZ, columns, rows;
    int reverseX, reverseZ;
    int outdoorEndZ, extensionX, extensionWidth, extensionEndZ;
    const FixedCell *fixed;
    unsigned fixedCount;
    int rotation;
} Projection;

static const FixedCell townInteriors[] = {
    {-5,9,43,-34}, {-5,7,-11,-19}, {-3,5,-11,-19}, {-3,6,-11,-19}, {1,9,-63,73},
    {3,9,-63,-28}, {2,7,-58,73}, {3,7,-58,73}, {2,5,-58,-28}, {3,5,-58,-28},
    {5,5,-112,51}, {-2,8,116,47}, {5,8,116,47}
};

#define SCHOOL(floor) {.page=floor, .divisor=819, .firstX=-4, .firstZ=-2, \
                       .columns=8, .rows=7, .reverseX=-2, .reverseZ=0}
static const Projection projections[MapOverlayCount] = {
    [MapSchoolGround] = SCHOOL(PaperGround),
    [MapSchoolUpper] = SCHOOL(PaperUpper),
    [MapOtherworldGround] = SCHOOL(PaperAltGround),
    [MapOtherworldUpper] = SCHOOL(PaperAltUpper),
    [MapSchoolRestored] = SCHOOL(PaperGround),
    [Map0S01] = {.page=PaperTown, .originU=33, .originV=-28},
    [MapOldTown] = {.page=PaperTown, .originU=19, .originV=1, .divisor=8192,
                    .outdoorEndZ=4, .extensionX=-1, .extensionWidth=2, .extensionEndZ=6,
                    .fixed=townInteriors, .fixedCount=sizeof townInteriors/sizeof townInteriors[0]},
    [MapChurch] = {.page=PaperTown, .originU=38, .originV=50, .rotation=2048}
};
#undef SCHOOL

bool mapLayoutRead(FILE *file, MapLayout *layout)
{
    if (!file || fread(layout, sizeof *layout, 1, file) != 1 || memcmp(layout->magic, "SHP3", 4) ||
        !layout->sheets || layout->sheets >= PaperLimit) return false;
    for (unsigned i = 0; i < PaperLimit; i++) {
        const PageInfo *page = &layout->pages[i];
        if (page->sheet > layout->sheets || page->above >= PaperLimit || page->below >= PaperLimit ||
            !memchr(page->label, 0, sizeof page->label)) return false;
    }
    return true;
}

bool mapOwned(const MapLayout *layout, uint32_t flags, unsigned page)
{
    return page > 0 && page < PaperLimit && layout->pages[page].sheet && (flags & (1u<<page));
}

void mapCollect(GameState *state, PaperPage page)
{
    if (page == PaperGround) state->paperMapFlags |= 0xffu<<PaperBasement;
    else if (page > PaperNone && page < PaperLimit) state->paperMapFlags |= 1u<<page;
}

PaperPage mapRoomPage(RoomId room)
{
    const RoomDescription *description = roomDescription(room);
    if (!description) return PaperNone;
    if (description->paperPage) return description->paperPage == PaperUnavailable ? PaperNone : description->paperPage;
    unsigned overlay = roomOverlay(room);
    return overlay < MapOverlayCount ? projections[overlay].page : PaperNone;
}

// As on PS1, zero and exact negative edges belong to the preceding chunk.
static int cellIndex(int position)
{
    return position/Cell-(position <= 0);
}

bool mapProject(const MapLayout *layout, const GameState *pose, MapPosition *position)
{
    unsigned overlay = roomOverlay(pose->room);
    if (overlay >= MapOverlayCount || !mapRoomPage(pose->room)) return false;
    const Projection *p = &projections[overlay];
    int x = pose->x, z = pose->z, cx = cellIndex(x), cz = cellIndex(z);
    int yaw = pose->yaw+p->rotation, u = p->originU, v = p->originV;
    if (p->columns) {
        int col = cx-p->firstX, row = cz-p->firstZ;
        if (col < 0 || col >= p->columns || row < 0 || row >= p->rows) return false;
        const int8_t *anchor = layout->anchors[col*p->rows+row];
        bool reverse = cx == p->reverseX && cz == p->reverseZ;
        int divisor = reverse ? -p->divisor : p->divisor;
        u = anchor[0]+(x-cx*Cell-Cell/2)/divisor;
        v = anchor[1]-(z-cz*Cell-Cell/2)/divisor;
        if (reverse) yaw += 2048;
    } else if (p->fixedCount && cz >= p->outdoorEndZ &&
               (cz >= p->extensionEndZ || cx < p->extensionX || cx >= p->extensionX+p->extensionWidth)) {
        unsigned i = 0;
        while (i < p->fixedCount && (p->fixed[i].x != cx || p->fixed[i].z != cz)) i++;
        if (i == p->fixedCount) return false;
        u = p->fixed[i].u;
        v = p->fixed[i].v;
    } else if (p->divisor) {
        u += x/p->divisor;
        v -= z/p->divisor;
    }
    *position = (MapPosition){160+u, 120+v, yaw&4095};
    return (unsigned)position->x < 320 && (unsigned)position->y < 240;
}
