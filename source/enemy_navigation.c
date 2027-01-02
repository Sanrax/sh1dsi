// SPDX-License-Identifier: GPL-3.0-only
// Adapted from bodyprog/collision/los.c.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "enemy_internal.h"
#include "field_random.h"

static int mul(int a, int b)
{
    return (int)(((int64_t)a*b) >> 12);
}

CombatPoint enemyAhead(CombatPoint from, int angle, int distance)
{
    return (CombatPoint){from.x+mul(distance,sinLerp(angle*8)), from.y,
                         from.z+mul(distance,cosLerp(angle*8))};
}

// func_8006F99C uses signed 16-bit offsets even on the final large shifts.
int enemyAvoid(unsigned self, CombatPoint player, CombatPoint from, int yaw, int distance)
{
    int best = -1;
    for (int i = 0; i < 15; i++) {
        int r = (fieldRandomNext(&enemyRandomState) >> 17) & 63;
        int offset = !i ? r-32 : (int16_t)(((256 << ((i+1)/2))+r)*(i&1 ? 1 : -1));
        if (best != -1 && abs(best) < abs(offset)) continue;
        if (!enemyPathBlocked(self,player,from,enemyAhead(from,yaw+offset,distance))) best = offset;
    }
    return best == -1 ? 4096 : enemyAngleDelta(yaw+best,0);
}
