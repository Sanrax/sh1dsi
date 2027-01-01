// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 sharedFunc_800DD2C4..800DF24C and 800D529C / 800D53AC.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "air_navigation.h"
#include "enemy_internal.h"

static int mul(int x, int y) { return (int)(((int64_t)x*y)>>12); }
static int minimum(int a, int b) { return a < b ? a : b; }
static int maximum(int a, int b) { return a > b ? a : b; }

static CombatPoint advance(CombatPoint p, int distance, int angle)
{
    p.x += mul(distance,sinLerp(angle*8));
    p.z += mul(distance,cosLerp(angle*8));
    return p;
}

static int targetHeight(const AirControl *c, CombatPoint point, int above)
{
    int floor = minimum(collisionFloor(point.x,point.z).height,c->actor->floorHeight);
    return maximum(airHeightLimit(c->player),floor-above);
}

static void destination(AirControl *c, bool flying, CombatPoint point)
{
    point.y = flying ? targetHeight(c,point,6144+airRandom()/2) : collisionFloor(point.x,point.z).height;
    c->actor->target = point;
    airNavigate(c);
}

void airAhead(AirControl *c, bool flying, int distance, int angle)
{
    destination(c,flying,advance(c->actor->pos,distance,angle));
}

void airAround(AirControl *c, bool flying, CombatPoint center, int radius)
{
    int distance = mul(radius,airRandom());
    destination(c,flying,advance(center,distance,airRandom()));
}

// 800DDE14, 800DE7E0 and 800DECC4 make a second probe after choosing the point.
void airPatrol(AirControl *c, int posture)
{
    AirScreamer *a = c->actor;
    int near = (posture+1+a->side)*4096;
    int far = near + (posture == 3 && a->side ? 12288 : 8192);
    int distance = (airDistance(&a->home,&a->pos)-near)/2;
    int angle = airBearing(&a->home,&a->pos)+mul(airRandom()-2048,1365);
    airAround(c,posture != 1,advance(a->home,distance,angle),far);
    airNavigate(c);
}

void airFollow(AirControl *c, bool flying)
{
    CombatPoint p = c->actor->headTarget;
    p.y = flying ? targetHeight(c,p,6963) : collisionFloor(p.x,p.z).height;
    c->actor->target = p;
    airNavigate(c);
}

void airApproach(AirControl *c, bool flying)
{
    AirScreamer *a = c->actor;
    const AirTarget *p = c->player;
    if (!flying) {
        destination(c,false,advance(p->pos,p->radius,airBearing(&p->pos,&a->pos)));
        return;
    }
    int angle = airBearing(&a->pos,&p->pos);
    int delta = enemyAngleDelta(angle,a->rotation.y);
    if (abs(delta) > 682 && airDistance(&a->pos,&p->pos) > p->radius+2*a->radius)
        angle += delta > 0 ? -682 : 682;
    else angle += 2048;
    bool behind = abs(enemyAngleDelta(angle,p->yaw)) > 1024;
    a->target = advance(p->pos,behind ? p->radius : p->radius/4,angle);
    a->target.y = maximum(p->pos.y+(behind ? p->offset : p->top),targetHeight(c,a->target,0)-8192);
    airNavigate(c);
}

// 800DEE24 projects the player's velocity and compensates for a blocked step.
int airIntercept(AirControl *c)
{
    AirScreamer *a = c->actor;
    const AirTarget *p = c->player;
    int heading = p->heading, speed = p->speed;
    if (p->dt > 0 && speed) {
        CombatPoint velocity = advance((CombatPoint){0},speed,heading);
        int dx = mul(p->dt,velocity.x), dz = mul(p->dt,velocity.z);
        CombatPoint end = p->pos;
        collisionMove(&end.x,&end.z,dx,dz,end.y);
        if (end.x != p->pos.x+dx || end.z != p->pos.z+dz) {
            speed = airDistance(&p->pos,&end)*4096/p->dt;
            heading = airBearing(&p->pos,&end);
        }
    }
    int delta = enemyAngleDelta(airBearing(&a->pos,&p->pos),a->rotation.y);
    int time = 40960;
    a->target = p->pos;
    if (delta >= -682 && delta < 682) {
        int closing = a->speed-mul(speed,cosLerp((a->rotation.y-heading)*8));
        int distance = airDistance(&a->pos,&p->pos);
        time = (int32_t)((uint32_t)distance<<12)/maximum(4096,closing);
        a->target = advance(p->pos,mul(speed,time),heading);
    }
    a->target.y = maximum(p->pos.y+p->top,targetHeight(c,a->target,0)-8192);
    airNavigate(c);
    return time;
}

bool airEvade(AirControl *c)
{
    AirScreamer *a = c->actor;
    int angle = airBearing(&a->headTarget,&a->pos);
    int original = airDistance(&a->headTarget,&a->pos);
    int distance = airRandom()*4+16384;
    int step = airRandom() < 2048 ? 256 : -256;
    bool level = airPosture(a) == 1;
    int best = -1;
    bool closer = false;
    for (int i = 0; i < 16; i++) {
        if ((unsigned)(enemyAngleDelta(i*step,0)+1706) >= 3413) continue;
        CombatPoint point = advance(a->pos,distance,angle+i*step);
        if (!level) point.y = targetHeight(c,point,6144+airRandom()/2);
        airClearPath(c,point,&point);
        int separation = airDistance(&a->headTarget,&point);
        int score = separation+2*airDistance(&a->pos,&point);
        if (score > best) {
            best = score+409;
            closer = separation < original;
            a->target = point;
        }
    }
    if (level) a->target.y = collisionFloor(a->target.x,a->target.z).height;
    airNavigate(c);
    return closer;
}

// 800DD2C4 searches around the player for eight clear approaches.
// func_8008F914 only restricts the original attract-mode demo.
static void placeAround(AirControl *c, int posture)
{
    AirScreamer *a = c->actor;
    CombatPoint player = c->player->pos;
    int delta = enemyAngleDelta(a->rotation.y,airBearing(&player,&a->pos));
    int step = (posture == 3) != (delta > 0) ? 512 : -512;
    int angle = a->rotation.y+2048;
    for (int i = 0; i < 8; i++, angle += step) {
        a->pos = advance(player,airRandom()*6+19*4096,angle);
        Floor floor = collisionFloor(a->pos.x,a->pos.z);
        a->pos.y = minimum(floor.height,0)-(posture == 1 ? 0 : 9011);
        a->target = player;
        a->target.y = a->pos.y;
        if (floor.type && airClearPath(c,a->target,NULL)) return;
    }
    a->pos = (CombatPoint){player.x+50*4096,2*airHeightLimit(c->player),player.z+50*4096};
}

// 800DD588 and 800DD834. The USA instructions at 0x800DD788 and 0x800DD9DC
// use the spawn's X coordinate as the base for the target Z calculation.
static bool placeGlide(AirControl *c, bool behind)
{
    AirScreamer *a = c->actor;
    CombatPoint p = c->player->pos;
    int step = behind && airRandom() >= 2048 ? -256 : 256;
    int angle = behind ? c->player->yaw+2048+((airRandom()-2048)>>5) : airRandom();
    for (int i = 0; i < 16; i++, angle += step) {
        int delta = enemyAngleDelta(c->player->yaw,angle);
        if (behind && delta >= -1024 && delta < 1024) continue;
        CombatPoint at = advance(p,20*4096,angle);
        Floor floor = collisionFloor(at.x,at.z);
        at.y = floor.height-8192;
        if (!floor.type || at.y < p.y-8192 || at.y > p.y || at.y < airHeightLimit(c->player)) continue;
        a->pos = at;
        a->rotation.y = angle+2048+((airRandom()-2048)>>4);
        at.z = at.x;
        a->target = advance(at,30*4096,a->rotation.y);
        if (airClearPath(c,a->target,NULL)) return true;
    }
    a->pos = (CombatPoint){p.x+50*4096,(behind ? 2 : 1)*airHeightLimit(c->player),p.z+50*4096};
    return false;
}

// 800DDA80, spawn step 11. Preserve the quadrant order from shared.h.
static void placeCrossing(AirControl *c)
{
    enum { South, North, West, East };
    AirScreamer *a = c->actor;
    int x = c->player->pos.x, z = c->player->pos.z;
    int column = x > 65536 ? 2 : x >= -32768;
    int row = z > 32768 ? 2 : z >= -32768;
    int side;
    switch (column+3*row) {
    case 0: side = -32768-x > -32768-z ? North : East; break;
    case 1: side = North; break;
    case 2: side = x-65536 > -32768-z ? North : West; break;
    case 3: side = East; break;
    case 4: {
        static const unsigned direction[] = {North,East,South,West};
        side = direction[((c->player->yaw-512)&4095)/1024];
        break;
    }
    case 5: side = West; break;
    case 6: side = -32768-x > z-32768 ? South : East; break;
    case 7: side = South; break;
    default: side = x-65536 > z-32768 ? South : West; break;
    }
    if (side == South || side == North) {
        a->pos.x = minimum(65536,maximum(-32768,(a->pos.x+x)/2));
        int square = 400*4096-mul(a->pos.x-x,a->pos.x-x);
        if (square < 0) {
            a->pos.z = z;
            side = a->pos.x < x ? West : East;
        } else {
            int d = sqrt64((uint64_t)square<<12);
            a->pos.z = side == South ? z+d : z-d;
        }
    } else {
        a->pos.z = minimum(32768,maximum(-32768,(a->pos.z+z)/2));
        int square = 400*4096-mul(a->pos.z-z,a->pos.z-z);
        if (square < 0) {
            a->pos.x = x;
            side = a->pos.z < z ? South : North;
        } else {
            int d = sqrt64((uint64_t)square<<12);
            a->pos.x = side == West ? x+d : x-d;
        }
    }
    a->rotation.y = side == South ? 2048 : side == North ? 0 : side == West ? 3072 : 1024;
    a->pos.y = -8192;
    airAhead(c,true,30*4096,a->rotation.y+((airRandom()-2048)>>7));
    airNavigate(c);
}

void airPlace(AirControl *c, int step)
{
    AirScreamer *a = c->actor;
    if (step == 64) {
        int posture = a->state == 4 ? 1 : a->state == 18 ? 2 : 3;
        placeAround(c,posture);
        airAhead(c,posture != 1,30*4096,a->rotation.y);
        a->timer = (posture == 1 ? 15 : posture == 2 ? 12 : 10)*4096;
        if (posture != 3) return;
    } else if (step == 65) placeCrossing(c);
    else if (!placeGlide(c,step == 66)) return;
    a->speed = c->tracks->speeds[9][0];
    a->timer = 10*4096;
}
