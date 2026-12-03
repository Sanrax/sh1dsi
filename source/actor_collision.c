// SPDX-License-Identifier: GPL-3.0-only
// Key interpolation and shape rotation from the original character collision.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include "actor_collision.h"

static int blend(int first, int next, int fraction)
{
    return first+(((next-first)*fraction)>>12);
}

ActorCollisionKey actorCollisionBlend(const ActorCollisionKey *first, const ActorCollisionKey *next,
                                      unsigned fraction)
{
    return (ActorCollisionKey){
        blend(first->topY,next->topY,fraction), blend(first->bodyBottomY,next->bodyBottomY,fraction),
        blend(first->hitBottomY,next->hitBottomY,fraction), blend(first->aimY,next->aimY,fraction),
        blend(first->bodyRadius,next->bodyRadius,fraction), blend(first->hitRadius,next->hitRadius,fraction),
        blend(first->hitX,next->hitX,fraction), blend(first->hitZ,next->hitZ,fraction),
        blend(first->bodyX,next->bodyX,fraction), blend(first->bodyZ,next->bodyZ,fraction)
    };
}

ActorCollision actorCollisionWorld(const ActorCollisionKey *shape, CombatPoint origin, int yaw)
{
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    int top = origin.y+shape->topY;
    return (ActorCollision){
        .body = {origin.x+((shape->bodyX*cosine+shape->bodyZ*sine)>>12),
                 origin.z+((shape->bodyZ*cosine-shape->bodyX*sine)>>12),
                 top, origin.y+shape->bodyBottomY, shape->bodyRadius},
        .hit = {origin.x+((shape->hitX*cosine+shape->hitZ*sine)>>12),
                origin.z+((shape->hitZ*cosine-shape->hitX*sine)>>12),
                top, origin.y+shape->hitBottomY, shape->hitRadius}
    };
}
