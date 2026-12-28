#ifndef SH1_MAP_DISCOVERY_H
#define SH1_MAP_DISCOVERY_H
#include <stdio.h>
#include "game_state.h"
#include "map_overlay.h"

enum { FirstMapMark = 868, MarkSchoolCircle = 930, MarkSchoolCheck = 931,
       MarkClockTower = 1120, MarkCourtyard308 = 1172, MarkCourtyardTopArrows = 1173,
       MarkCourtyardQuestion = 1202 };

static inline bool mapMarkValid(unsigned id)
{
    return id >= FirstMapMark && id < GameEventWords*32;
}

enum { VisitBytes = 16 };
bool mapLoadVisits(FILE *file, unsigned count, MapOverlay overlay);
void mapDiscover(GameState *state);
void mapStoryMarks(GameState *state);

#endif
