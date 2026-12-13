// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 Event_Update and Event_CollideObbCheck. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include "map_discovery.h"
#include "room.h"

// USA e_EventFlag values referenced by map-specific scripts.
enum {
    MarkBradburyLeft = 886, MarkBachmanBottom = 888, MarkElroyBottom = 890, MarkSouthEastCross = 892,
    MarkBlochLeft = 900, MarkLevinTop = 902, MarkBlochRight = 904, MarkLevinBottom = 906, MarkLevinCross = 908,
    MarkGordonArrows = 914, MarkBridgeCross = 922, MarkBridgeCorrection = 923, MarkBridgeArrow = 924,
    MarkBridgeApproach = 925, MarkChurchCircle = 926, MarkChurchCheck = 927, MarkGordonSign = 932,
    MarkLobbyArrows = 1069, MarkEastArrows = 1079, MarkClassroomArrows = 1301, MarkReserveArrows = 1311,
    MarkValveSign = 1364
};

typedef struct {
    int32_t x, z;
    uint16_t required, flag;
    uint8_t overlay, trigger, param0, param1;
} Visit;
_Static_assert(sizeof(Visit) == 16, "map visit layout");

enum { VisitBox = 1, VisitOriented = 4, MaxVisits = 48 };
static Visit visits[MaxVisits];
static unsigned visitCount;

bool mapLoadVisits(FILE *file, unsigned count)
{
    visitCount = 0;
    if (count > MaxVisits || fread(visits, sizeof *visits, count, file) != count) return false;
    for (unsigned i = 0; i < count; i++) {
        const Visit *v = &visits[i];
        if (!mapMarkValid(v->flag) || v->required >= GameEventWords*32 ||
            v->overlay >= MapOverlayCount || (v->trigger != VisitBox && v->trigger != VisitOriented) ||
            !v->param1) return false;
    }
    visitCount = count;
    return true;
}

static bool inside(const Visit *v, int x, int z)
{
    // Subtract after widening in case an invalid position reaches the test.
    int64_t dx = (int64_t)x-v->x, dz = (int64_t)z-v->z;
    if (v->trigger == VisitBox)
        return llabs(dx) <= v->param0*1024 && llabs(dz) <= v->param1*1024;
    int width = v->param1*256;
    if (llabs(dx) > 2*width || llabs(dz) > 2*width) return false;
    int s = sinLerp(-128*v->param0), c = cosLerp(-128*v->param0);
    int depth = (-dx*s+dz*c)>>12;
    return (unsigned)depth <= 4*4096 && llabs((dx*c+dz*s)>>12) <= width;
}

void mapDiscover(GameState *state)
{
    MapOverlay overlay = roomOverlay(state->room);
    // MAP2_S00 enables the bridge cross trigger in the approach chunks.
    if (overlay == MapOldTown) {
        int cx = state->x/(40*4096), cz = state->z/(40*4096)-(state->z <= 0);
        if ((cx == 4 && cz == -2) || (cx == 5 && (cz == -2 || cz == -3)))
            gameSetEvent(state, MarkBridgeApproach, !gameEvent(state, MarkBridgeCorrection));
    }
    for (unsigned i = 0; i < visitCount; i++) {
        const Visit *v = &visits[i];
        if (v->overlay != overlay || gameEvent(state, v->flag) ||
            (v->required && !gameEvent(state, v->required))) continue;
        if (inside(v, state->x, state->z)) {
            gameSetEvent(state, v->flag, true);
            break; // One SysState_EventSetFlag per update.
        }
    }
}

// Map-specific flags raised by scripts rather than generic event records.
void mapStoryMarks(GameState *state)
{
    unsigned story = state->schoolFlags;
    if (state->flags & (SunPlaced | MoonPlaced)) gameSetEvent(state, MarkClockTower, true);
    if ((state->flags & LatchOpen) || (story & RestoredEastLatch)) gameSetEvent(state, MarkEastArrows, true);
    if (story & RestoredLobbyLatch) gameSetEvent(state, MarkLobbyArrows, true);
    if (state->lockerFlags & LibraryReserveUnlocked) gameSetEvent(state, MarkReserveArrows, true);
    if (story & ClassroomDoorUnlocked) gameSetEvent(state, MarkClassroomArrows, true);
    if (story & RoofValveSign) gameSetEvent(state, MarkValveSign, true);
    if (story & GordonAddressMarked) gameSetEvent(state, MarkGordonSign, true);
    if (story & GordonDoorUnlocked) gameSetEvent(state, MarkGordonArrows, true);
    if (state->campaignFlags & ChurchMarked) gameSetEvent(state, MarkChurchCircle, true);
    if (state->room == BalkanChurch) gameSetEvent(state, MarkChurchCheck, story & DrawbridgeKeyTaken);
    if (story & DrawbridgeLowered && gameEvent(state, MarkBridgeCross)) {
        gameSetEvent(state, MarkBridgeCorrection, true);
        gameSetEvent(state, MarkBridgeArrow, true);
    }
    if (gameEvent(state, MarkBradburyLeft) && gameEvent(state, MarkBachmanBottom) && gameEvent(state, MarkElroyBottom))
        gameSetEvent(state, MarkSouthEastCross, true);
    if (gameEvent(state, MarkBlochLeft) && gameEvent(state, MarkLevinTop) &&
        gameEvent(state, MarkBlochRight) && gameEvent(state, MarkLevinBottom))
        gameSetEvent(state, MarkLevinCross, true);
}
