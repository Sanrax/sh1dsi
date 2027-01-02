// SPDX-License-Identifier: GPL-3.0-only
// Adapted from bodyprog/collision/los.c.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "enemy_internal.h"
#include "field_random.h"
#include "collision.h"

static int mul(int a, int b)
{
    return (int)(((int64_t)a*b) >> 12);
}

// func_8006FD90 uses the signed box offset twice on the far endpoint.
bool enemySightClear(CombatPoint from, CombatPoint player, int aimY, bool flashlight)
{
    if (flashlight) from.y = player.y = player.y-6553;
    else {
        from.y += aimY;
        player.y += 2*aimY-4505;
    }
    return !collisionBlocksLine(from,player);
}

CombatPoint enemyAhead(CombatPoint from, int angle, int distance)
{
    return (CombatPoint){from.x+mul(distance,sinLerp(angle*8)), from.y,
                         from.z+mul(distance,cosLerp(angle*8))};
}

// Los_CharaHeadingAngleGet with the full-circle span.
// Compare squared distances in Q6, preserving the first choice on ties.
int enemyHeading(unsigned self, CombatPoint player, CombatPoint from, int distance,
                 int x, int z, bool toward)
{
    int best = toward ? INT32_MAX : 0, result = 4096;
    for (int i = 0; i < 12; i++) {
        int angle = (i*30+(int)(fieldRandomNext(&enemyRandomState)>>17)%30)*4096/360;
        CombatPoint to = enemyAhead(from,angle,distance);
        if (enemyPathBlocked(self,player,from,to)) continue;
        int dx = (x-to.x)>>6, dz = (z-to.z)>>6;
        int d = dx*dx+dz*dz;
        if (toward ? d < best : d > best) {
            best = d;
            result = enemyAngleDelta(angle,0);
        }
    }
    return result;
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
