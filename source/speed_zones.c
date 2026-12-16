// SPDX-License-Identifier: GPL-3.0-only
// Adapted from Map_SpeedZoneTypeGet and map_info.c.
// Copyright (C) 2026 shdecompilations
#include "room.h"

typedef struct { int16_t minX, maxX, minZ, maxZ; } SpeedArea;

static bool contains(const SpeedArea *area, int x, int z)
{
    return x >= area->minX*4096 && x <= area->maxX*4096 &&
           z >= area->minZ*4096 && z <= area->maxZ*4096;
}

static bool anyArea(const SpeedArea *areas, unsigned count, int x, int z)
{
    for (unsigned i = 0; i < count; i++)
        if (contains(&areas[i], x, z)) return true;
    return false;
}

int mapRunSpeed(MapOverlay map, int x, int z)
{
    enum { Slow = 14336, Normal = 16384, Fast = 20480 };
    static const SpeedArea oldTownFast[] = {{-320, 280, -240, 200}, {-40, 40, 200, 240}};
    static const SpeedArea oldTownNormal = {-280, -80, 200, 400};
    static const SpeedArea schoolBoth[] = {
        {-120, -40, 40, 80}, {-40, 0, 160, 200}, {-40, 0, 0, 40}, {40, 120, 40, 80},
        {120, 160, 0, 40}, {120, 160, 160, 200}, {-80, 0, -80, 0}
    };
    static const SpeedArea schoolNormal = {40, 80, -40, 0};
    static const SpeedArea schoolOtherworld = {0, 80, -40, 0};
    static const SpeedArea church[] = {
        {-80, -40, -40, 0}, {-120, -40, -120, -80}, {-120, -80, -160, -120},
        {160, 200, -40, 0}, {80, 160, -120, -80}
    };
    switch (map) {
    case MapSchoolGround:
    case MapSchoolUpper:
    case MapSchoolRestored:
    case MapOtherworldGround:
    case MapOtherworldUpper:
    case MapSchoolBoss: {
        bool otherworld = map == MapOtherworldGround || map == MapOtherworldUpper || map == MapSchoolBoss;
        return contains(otherworld ? &schoolOtherworld : &schoolNormal, x, z) ||
               anyArea(schoolBoth, sizeof schoolBoth/sizeof schoolBoth[0], x, z) ? Normal : Slow;
    }
    case Map0S00:
    case MapOldTown:
        if (anyArea(oldTownFast, sizeof oldTownFast/sizeof oldTownFast[0], x, z)) return Fast;
        return contains(&oldTownNormal, x, z) ? Normal : Slow;
    case MapChurch:
        return anyArea(church, sizeof church/sizeof church[0], x, z) ? Normal : Slow;
    default:
        return Slow;
    }
}
