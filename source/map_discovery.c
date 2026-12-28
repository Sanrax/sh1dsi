// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 Event_Update and Event_CollideObbCheck. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include "map_discovery.h"
#include "map_trigger.h"
#include "room.h"
#include "room_contract.h"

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
_Static_assert(sizeof(Visit) == VisitBytes, "map visit layout");

static Visit visits[VisitLimit];
static unsigned visitCount;

bool mapLoadVisits(FILE *file, unsigned count, MapOverlay overlay)
{
    visitCount = 0;
    if (count > VisitLimit || fread(visits, sizeof *visits, count, file) != count) return false;
    for (unsigned i = 0; i < count; i++) {
        const Visit *v = &visits[i];
        if (!roomPointValid(v->x, v->z) || !mapMarkValid(v->flag) || v->required >= GameEventWords*32 ||
            v->overlay != overlay || (v->trigger != MapTriggerBox && v->trigger != MapTriggerOriented) ||
            !v->param1) return false;
    }
    visitCount = count;
    return true;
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
        if (mapTriggerContains(state, v->x, v->z, v->trigger, v->param0, v->param1)) {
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
    if (state->room == BalkanChurch) gameSetEvent(state, MarkChurchCheck, gameEvent(state, DrawbridgeKeyTaken));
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
