// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 sharedFunc_800DBF88..800DC894 and 800D4AEC..800D5274.
// Copyright (C) 2026 shdecompilations
#include <limits.h>
#include <stdlib.h>
#include "air_navigation.h"
#include "enemy_internal.h"

static int mul(int x, int y) { return (int)(((int64_t)x*y)>>12); }

static bool solid(Floor floor)
{
    return floor.type != 0 && floor.type != 7 && floor.type != 12;
}

static bool lowCeiling(const AirControl *c, int distance)
{
    const AirScreamer *a = c->actor;
    CombatPoint to = (c->flight->flags & (1<<27)) ? a->target2 : a->target;
    CeilingHit ceiling = collisionCeiling(c->ceilings,a->pos.x,a->pos.z,to.x-a->pos.x,to.z-a->pos.z);
    int lower = a->pos.y > to.y ? a->pos.y : to.y;
    return ceiling.distance <= distance && lower+a->top < ceiling.height &&
           collisionFloor(a->pos.x,a->pos.z).height+a->top >= ceiling.height;
}

bool airFloored(const AirScreamer *a)
{
    return collisionFloor(a->pos.x,a->pos.z).height-819 < a->pos.y;
}

bool airCanGlide(const AirControl *c)
{
    if (c->player->dark) return false;
    const AirScreamer *a = c->actor;
    CombatPoint to = {a->pos.x+2*sinLerp(8*a->rotation.y),a->pos.y+2048,a->pos.z+2*cosLerp(8*a->rotation.y)};
    return airClearPath(c,to,NULL);
}

bool airCanRise(const AirControl *c)
{
    const AirScreamer *a = c->actor;
    Floor floor = collisionFloor(a->pos.x,a->pos.z);
    return !solid(floor) || floor.height+2*a->top >= collisionCeiling(c->ceilings,a->pos.x,a->pos.z,0,0).height;
}

bool airCanLand(const AirScreamer *a)
{
    Floor floor = collisionFloor(a->pos.x,a->pos.z);
    return solid(floor) && floor.height <= 12288;
}

bool airLanded(const AirControl *c)
{
    const AirScreamer *a = c->actor;
    return (a->anim.status == 2*AirHover+1 || a->anim.status == 2*AirHoverLoop+1) &&
           airCanLand(a) && ((a->fall >= 0 && airFloored(a)) || lowCeiling(c,4096));
}

int airGlideExit(const AirControl *c)
{
    const AirScreamer *a = c->actor;
    if (a->anim.status != 2*AirGlide+1) return 0;
    if ((a->flags & (1<<29)) || c->player->dark) return 1;
    if (!airCanLand(a) || !(airFloored(a) || lowCeiling(c,8192))) return 0;
    int x = a->pos.x+mul(sinLerp(a->heading*8),a->speed);
    int z = a->pos.z+mul(cosLerp(a->heading*8),a->speed);
    Floor ahead = collisionFloor(x,z);
    return !solid(ahead) || ahead.height+4915 > a->pos.y ? 1 : 2;
}

int airWalkExit(const AirControl *c)
{
    const AirScreamer *a = c->actor;
    if (a->anim.status != 2*AirWalk+1 && a->anim.status != 2*AirIdle+1) return 0;
    if (a->pos.y >= collisionFloor(a->pos.x,a->pos.z).height-2867) return 0;
    if (airCanGlide(c) && a->speed > 6144) return 2;
    return collisionCeiling(c->ceilings,a->pos.x,a->pos.z,0,0).height < a->pos.y+a->top-8192;
}

bool airFarFromHome(const AirScreamer *a)
{
    return a->mode == 1 && airDistance(&a->pos,&a->home) > 40*4096;
}

int airRetreatChance(const AirControl *c, int distance)
{
    const AirScreamer *a = c->actor;
    if (a->pattern != 5 || a->mode == 3) return 0;
    int chance = distance < 40960 ? (40960-distance)/128 : 0;
    chance += airThreat(a,c->player)/5-(a->side ? 818 : 0);
    if (a->health > 300*4096) chance /= 2;
    if (a->mode == 1) return (c->self&1) ? chance/2 : 0;
    if (a->mode == 0 && !(c->self&1)) chance /= 2;
    return chance;
}

int airAttackChance(const AirControl *c, int distance)
{
    const AirScreamer *a = c->actor;
    int extra = a->side ? 818 : 0;
    int chance = 1638+extra;
    switch (a->pattern) {
    case 1: case 4:
        if (distance < 40960) chance += (40960-distance)/64;
        break;
    case 2: chance = 2867+extra; break;
    case 3: chance = 4096; break;
    case 5: chance = 819+extra*2; break;
    }
    return chance+(airThreat(a,c->player)-4096)/8;
}

int airHeightLimit(const AirTarget *player)
{
    int limit = player->pos.y-8192;
    return limit < -12288 ? limit : -12288;
}

bool airClearPath(const AirControl *c, CombatPoint target, CombatPoint *reached)
{
    const AirScreamer *a = c->actor;
    CombatPoint from = a->pos;
    if (airPosture(a) == 1) target.y = from.y;
    CollisionRay ray = collisionTrace(from,target,c->bodies,c->count);
    int x = ray.point.x-from.x, z = ray.point.z-from.z;
    CeilingHit ceiling = collisionCeiling(c->ceilings,from.x,from.z,x,z);
    if (ray.point.y+a->top < ceiling.height) {
        if (target.y < from.y && ceiling.height < from.y+a->top) {
            ray.point.y = ceiling.height-a->top;
        } else if (ceiling.distance < ray.distance) {
            int alpha = ceiling.distance*4096/ray.distance;
            ray.hit = true;
            ray.point = (CombatPoint){from.x+mul(x,alpha),from.y+mul(target.y-from.y,alpha),from.z+mul(z,alpha)};
            ray.height = ray.point.y;
        }
    }
    if (reached) {
        *reached = ray.point;
        // 800D4AEC copies the point before randomizing the scratch height.
        if (ray.hit) {
            airRandom();
            if (airHeightLimit(c->player) >= ray.height) airRandom();
        }
    }
    return !ray.hit;
}

// 800D4E84. Probe nine directions around half the yaw error. Prefer the
// smallest turn for a tie, then interpolate altitude along the two legs.
void airNavigate(AirControl *c)
{
    AirScreamer *a = c->actor;
    CombatPoint point;
    if (airClearPath(c,a->target,&point)) {
        a->target2 = point;
        return;
    }
    c->flight->flags |= 1<<27;
    int yaw = a->rotation.y;
    int error = enemyAngleDelta(airBearing(&a->pos,&a->target),yaw);
    if (abs(error) < 129) {
        CombatPoint to = {a->pos.x+2*sinLerp(yaw*8),a->pos.y,a->pos.z+2*cosLerp(yaw*8)};
        CollisionRay front = collisionTrace(a->pos,to,c->bodies,c->count);
        if (front.hit && airHeightLimit(c->player) < front.height) {
            a->target2 = front.point;
            a->target2.y = front.height-6144;
            return;
        }
    }
    int budget = airDistance(&a->pos,&a->target) - airDistance(&a->pos,&point) + 32768;
    int best = INT_MAX, turn = 4096;
    for (int i = -4; i <= 4; i++) {
        int angle = yaw + error/2 + 256*i;
        point = (CombatPoint){a->pos.x+8*sinLerp(angle*8),a->target.y,a->pos.z+8*cosLerp(angle*8)};
        int distance = airClearPath(c,point,&point) ? 32768 : airDistance(&a->pos,&point);
        int cost = mul(budget-distance,airDistance(&point,&a->target));
        int delta = abs(enemyAngleDelta(angle,yaw));
        if (cost < best || (cost == best && delta < turn)) {
            best = cost;
            turn = delta;
            a->target2 = point;
        }
    }
    int first = airDistance(&a->target2,&a->pos);
    int last = airDistance(&a->target2,&a->target);
    if (!(first+last)) {
        a->target2.y = a->target.y;
        return;
    }
    int y = mul(a->target.y,first)+mul(a->pos.y,last);
    a->target2.y = (int32_t)((uint32_t)y<<12)/(first+last);
    airClearPath(c,point,&point);
}
