// SPDX-License-Identifier: GPL-3.0-only
// Adapted from maps/common/characters/groaner.c (MAP2_S00).
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "enemy_internal.h"
#include "field_random.h"
#include "collision.h"
#include "groaner_control.h"

static int randomBelow(int limit)
{
    return (fieldRandomNext(&enemyRandomState) >> 17) % limit;
}

static int mul(int a, int b)
{
    return (int)(((int64_t)a*b) >> 12);
}

static int distanceQ6(int dx, int dz)
{
    int x = dx >> 6, z = dz >> 6;
    return 64*sqrt32(x*x+z*z);
}

static int approach(int value, int goal, int step)
{
    if (value < goal-step) return value+step;
    if (value > goal+step) return value-step;
    return goal;
}

static void turn(Groaner *g, int goal, int dt, int count)
{
    for (int i = 0; i < count; i++) {
        int delta = enemyAngleDelta(goal,g->yaw);
        if (abs(delta) <= (dt >> 3)+1) {
            g->yaw = goal;
            return;
        }
        g->yaw += delta > 0 ? dt >> 2 : -(dt >> 2);
    }
}

void groanerInit(Groaner *g, CombatPoint pos, int yaw, int difficulty, bool flag134)
{
    *g = (Groaner){.pos=pos, .state=DogPatrol, .flags=DogAlert, .yaw=yaw, .heading=yaw,
                   .targetX=pos.x, .targetZ=pos.z};
    g->health = 210*4096 + randomBelow(70*4096);
    if ((difficulty == 0 && !randomBelow(8)) || (difficulty > 0 && !randomBelow(4))) g->health *= 2;
    g->scale = 3840+randomBelow(512);
    if (difficulty > 0) g->scale += g->scale/8;
    else {
        if (difficulty < 0) g->scale -= g->scale/16;
        g->scale = mul(g->scale,flag134 ? 3686 : 3276);
    }
    actorMotionStart(&g->motion.anim,DogWalk,371);
}

// func_80070360 and func_8006FD90. A sound can alert through a wall.
// The second ray uses the original signed box offsets on both endpoints.
static bool detect(const Groaner *g, const GroanerTarget *p, const GroanerSight sight[3],
                   int distance, int bearing)
{
    if (mul(2457,p->noise) > (distance >> 8)) return true;
    int index = lightingDark() ? 0 : lightingAllowsFlashlight() ? 1 : 2;
    int cone = 4096-2*abs(enemyAngleDelta(bearing,g->yaw));
    if (distance > sight[index].base + mul(sight[index].step,mul(cone,cone))) return false;
    CombatPoint from = g->pos, to = p->pos;
    if (index == 1) from.y = to.y = p->pos.y-6553;
    else {
        from.y += g->motion.shape.aimY;
        to.y += 2*g->motion.shape.aimY-4505;
    }
    return !collisionBlocksLine(from,to);
}

static CombatPoint ahead(const Groaner *g, int angle, int distance)
{
    return (CombatPoint){g->pos.x+mul(distance,sinLerp(angle*8)), g->pos.y,
                         g->pos.z+mul(distance,cosLerp(angle*8))};
}

// Los_CharaHeadingAngleGet with the full-circle span used by the Groaner.
// Compare squared distances in Q6, preserving the first choice on ties.
static int heading(const Groaner *g, const GroanerTarget *p, int distance, int x, int z, bool toward)
{
    int best = toward ? INT32_MAX : 0, result = 4096;
    for (int i = 0; i < 12; i++) {
        int angle = (i*30+randomBelow(30))*4096/360;
        CombatPoint to = ahead(g,angle,distance);
        if (enemyPathBlocked(p->self,p->pos,g->pos,to)) continue;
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
static int avoid(const Groaner *g, const GroanerTarget *p, int distance)
{
    int best = -1;
    for (int i = 0; i < 15; i++) {
        int r = randomBelow(64);
        int offset = !i ? r-32 : (int16_t)(((256 << ((i+1)/2))+r)*(i&1 ? 1 : -1));
        if (best != -1 && abs(best) < abs(offset)) continue;
        if (!enemyPathBlocked(p->self,p->pos,g->pos,ahead(g,g->yaw+offset,distance))) best = offset;
    }
    return best == -1 ? 4096 : enemyAngleDelta(g->yaw+best,0);
}

static void patrol(Groaner *g, const GroanerTarget *p)
{
    int dt = p->dt;
    g->speed = approach(g->speed,g->scale/2,6*dt);
    if (g->flags & DogTurning) {
        int delta = enemyAngleDelta(g->angle,g->yaw);
        if (abs(delta) > ((dt/3)>>2)+1) g->yaw += delta > 0 ? mul(dt,682) : -mul(dt,682);
        else {
            g->yaw = g->angle;
            g->flags &= ~DogTurning;
        }
    } else {
        int x = g->pos.x-g->targetX, z = g->pos.z-g->targetZ;
        // WalkForward compares the signed offsets before taking absolute values.
        int d = x > z ? abs(x)+abs(z>>1) : abs(x>>1)+abs(z);
        if (enemyPathBlocked(p->self,p->pos,g->pos,ahead(g,g->yaw,3481))) {
            g->angle = avoid(g,p,3481);
            g->flags |= DogTurning;
        } else if (8192+randomBelow(16384) < d &&
                   abs(enemyAngleDelta(g->yaw,combatDirection(x,z))) < 512+randomBelow(64)) {
            int tx = g->targetX+randomBelow(4096)-2048;
            int tz = g->targetZ+randomBelow(4096)-2048;
            g->angle = heading(g,p,3481,tx,tz,true);
            g->flags |= DogTurning;
        }
        if (g->angle == 4096) g->angle = -g->yaw;
    }
    if (g->motion.anim.status == 2*DogWalk+1 && (g->flags & DogAlert) && (g->flags & DogDetected)) {
        g->state = DogChase;
        g->motion.anim.status = 2*DogRun;
        g->flags = (g->flags & ~DogTurning) | DogPursuing;
    }
}

static void run(Groaner *g, int dt, bool circle)
{
    g->timer = approach(g->timer,0,dt);
    turn(g,g->angle,dt,circle ? 2 : 3);
    int delta = enemyAngleDelta(g->angle,g->yaw);
    int limit = mul(g->scale,14745);
    // ControlRunForward uses a signed turn, Control4 tests the avoidance timer.
    if (circle ? g->timer < 0 : delta >= 227) limit = mul(limit,4096-(((delta-227)*3)>>1));
    g->speed = approach(g->speed,limit,mul(dt,38912));
}

static void redirect(Groaner *g, const GroanerTarget *p, bool blocked, int ray, bool circle)
{
    int length;
    if (circle) length = 6144-randomBelow(1536);
    else length = blocked ? ray+randomBelow(ray>>2) : 6144+randomBelow(1536);
    g->angle = heading(g,p,length,g->targetX,g->targetZ,!circle);
    if (g->angle == 4096) g->angle = avoid(g,p,3*(circle ? length : ray)/4);
    if (blocked) g->timer = -(1536+randomBelow(1536));
    else g->timer = circle ? 3072+randomBelow(3072) : 1536+randomBelow(4608);
}

static void chase(Groaner *g, const GroanerTarget *p, int distance, int bearing)
{
    if (g->flags & DogPushed) return;
    if (g->flags & DogStarted) g->timer = 0;
    int limit = 16384+randomBelow(16384);
    CombatPoint to = {p->pos.x,g->pos.y-409,p->pos.z};
    bool wall = collisionBlocksLine(g->pos,to);
    if (distance < limit && !wall) g->angle = bearing;
    else {
        int ray = 3686-randomBelow(921);
        bool blocked = enemyPathBlocked(p->self,p->pos,g->pos,ahead(g,g->yaw,ray));
        if ((!g->timer || (g->timer > 0 && blocked && (wall || distance < ray))) || !randomBelow(32))
            redirect(g,p,blocked,ray,false);
    }
    run(g,p->dt,false);
    int height = g->pos.y-p->pos.y;
    bool leap = distance <= 12288 && (distance < 6144 || randomBelow(4096) > distance/12);
    if (leap && !wall && p->available && abs(height) < 3276 &&
        abs(enemyAngleDelta(bearing,g->yaw)) < 341) {
        g->state = DogAttack;
        g->motion.anim.status = 2*DogWindup;
    } else if (distance < 4915 && (!p->available || !randomBelow(16))) {
        g->state = DogCircle;
    } else if (!(g->flags & DogDetected) &&
               (distance > 49152 || (!randomBelow(128) && distance > 24576))) {
        g->state = DogPatrol;
        g->motion.anim.status = 2*DogWalk;
        g->motion.relative = 100;
        g->flags &= ~DogPursuing;
    }
}

static void circle(Groaner *g, const GroanerTarget *p, int distance)
{
    int dt = p->dt;
    if (g->flags & DogPushed) return;
    if (!(g->flags & DogStarted)) {
        g->elapsed = g->timer = 0;
        g->flags |= DogStarted;
    }
    int ray = 3686-randomBelow(921);
    bool blocked = enemyPathBlocked(p->self,p->pos,g->pos,ahead(g,g->yaw,ray));
    if (!g->timer || !randomBelow(32) || (blocked && g->timer >= 0))
        redirect(g,p,blocked,ray,true);
    run(g,dt,true);
    int chance = 0;
    g->elapsed += dt;
    if (g->elapsed > 24576)
        chance = g->elapsed > 30720 ? 2048 : 1024+(mul(g->elapsed-24576,6144)>>2);
    if (distance > 14336)
        chance += distance > 21504 ? 2048 : 1024+(mul(distance-14336,7168)>>2);
    if (randomBelow(4096) < chance) g->state = DogChase;
}

static bool leap(Groaner *g, const GroanerTarget *p, int distance, int bearing)
{
    ActorMotion *anim = &g->motion.anim;
    unsigned clip = anim->status/2;
    int frame = anim->time>>12;
    if (clip == DogWindup || (frame >= 214 && frame <= 222)) {
        turn(g,bearing,p->dt,2);
        g->heading = g->yaw;
    } else {
        g->heading += mul(p->dt,771);
        if (g->heading > g->yaw+512) g->heading = g->yaw+512;
    }
    if (clip == DogWindup) g->speed = approach(g->speed,0,mul(p->dt,38912));
    else if (clip == DogLeap && !(g->flags & DogJumping)) {
        g->flags |= DogJumping;
        g->speed = 2*(distance-942-573);
        if (g->speed > 18432) g->speed = 18432;
        g->request = 2;
        g->fall = mul(p->pos.y-g->pos.y-5734,9625);
    }
    if (frame >= 222 && frame <= 235) {
        g->fall += p->gravity;
        g->speed = approach(g->speed,0,mul(p->dt,1228));
    } else if (frame >= 236 && frame <= 242) {
        g->speed = approach(g->speed,0,mul(p->dt,4915));
    }
    if (clip == DogRun) {
        g->state = DogCircle;
        g->yaw += 512;
        g->lastYaw += 512;
        actorMotionStart(anim,DogRun,363);
        g->flags &= ~DogJumping;
    }
    return frame >= 222 && frame <= 223;
}

// sharedFunc_800E33DC_2_s00. Damage is processed before choosing the
// current control routine, including on a frame that interrupts a leap.
void groanerHurt(Groaner *g, const GroanerTarget *p, int damage, CombatPoint impulse)
{
    if (!damage || g->health < 0) return;
    if (g->health) g->request = 4;
    g->targetX = p->pos.x;
    g->targetZ = p->pos.z;
    g->flags |= DogDetected | DogPushed;
    g->health = combatRemainingHealth(g->health,damage);
    int d = distanceQ6(impulse.x,impulse.z);
    g->heading = impulse.x || impulse.z ? combatDirection(impulse.x,impulse.z) : p->yaw;
    int angle = enemyAngleDelta(g->heading+2048,g->yaw);
    g->spin = d/4 > 1024 ? d/4 : 1024;
    g->speed = d*4096/4915;
    g->fall += impulse.y*4096/4915;
    ActorMotion *anim = &g->motion.anim;
    int clip = anim->status/2;
    bool front = abs(angle) < 512;
    if (g->flags & DogProne) {
        g->spin = 0;
        if (g->health && (clip == DogStunFront || clip == DogStunRight || clip == DogStunLeft)) {
            int start = clip == DogStunFront ? 78 : clip == DogStunRight ? 165 : 319;
            g->motion.relative = anim->status & 1 ? (anim->time>>12)-start : 0;
            anim->status = 2*(clip == DogStunFront ? DogGroundFront :
                              clip == DogStunRight ? DogGroundRight : DogGroundLeft);
        }
    } else if (g->health <= 100*4096) {
        g->flags |= DogProne | DogFell;
        anim->status = 2*(front ? DogFallForward : angle > 0 ? DogFallRight : DogFallLeft);
        g->state = front ? DogDownFront : angle > 0 ? DogDownRight : DogDownLeft;
    } else if (!(g->flags & DogPursuing)) {
        int recoil = front ? DogRecoilFront : angle > 0 ? DogRecoilRight : DogRecoilLeft;
        if (clip != recoil) anim->status = 2*recoil;
        g->state = DogRecoil;
    }
}

static void down(Groaner *g, int dt, GroanerStep *step)
{
    if (!(g->flags & DogPushed)) g->speed = approach(g->speed,0,mul(dt,7372));
    if (g->state == DogDeath) {
        g->health = -1;
        return;
    }
    if (!(g->flags & DogAirborne)) g->flags &= ~DogSliding;
    int frame = g->motion.anim.time>>12;
    bool front = g->state == DogDownFront, right = g->state == DogDownRight;
    if (front ? (frame >= 39 && frame <= 48) :
        ((frame >= 134 && frame < 157) || (frame >= 288 && frame < 311))) g->flags |= DogSliding;
    if (g->flags & DogSliding) {
        int scale = g->flags & DogAlert ? (front ? 21845 : 6944) : (front ? 13184 : 4006);
        int distance = mul(dt,scale);
        int angle = g->yaw + (front ? 2048 : right ? -1024 : 1024);
        step->x = mul(distance,sinLerp(angle*8));
        step->z = mul(distance,cosLerp(angle*8));
    }
    unsigned clip = g->motion.anim.status/2;
    if (!(g->flags & DogAirborne) && !g->health &&
        (clip == DogStunFront || clip == DogStunRight || clip == DogStunLeft)) {
        g->motion.relative = 0;
        g->motion.anim.status = 2*(clip == DogStunFront ? DogJumpDeath :
                                  clip == DogStunRight ? DogRightDeath : DogLeftDeath);
        g->state = DogDeath;
    }
}

static void pushed(Groaner *g, int dt)
{
    if (!(g->flags & DogAirborne)) {
        int brake = g->motion.anim.status == 2*DogRun+1 ? 29488 : 7372;
        g->speed = approach(g->speed,0,mul(dt,brake));
    }
    if (g->spin > 0) {
        int delta = enemyAngleDelta(g->heading+2048,g->yaw);
        int side = abs(delta) < 512 ? -2048 : delta > 0 ? -1024 : 1024;
        int goal = g->heading-side;
        int diff = enemyAngleDelta(goal,g->yaw);
        int step = mul(dt,g->spin);
        g->yaw += diff > 0 ? step : -step;
        if ((enemyAngleDelta(goal,g->yaw) > 0) != (diff > 0) || !enemyAngleDelta(goal,g->yaw)) {
            g->spin = 0;
            g->yaw = goal;
        }
        g->spin = approach(g->spin,0,mul(dt,1365));
    } else if (g->speed < 921) g->flags &= ~DogPushed;
}

GroanerStep groanerControl(Groaner *g, const GroanerTarget *p, const GroanerSight sight[3])
{
    GroanerStep step = {0};
    int x = p->pos.x-g->pos.x, z = p->pos.z-g->pos.z;
    int distance = distanceQ6(x,z), bearing = combatDirection(x,z), dt = p->dt;
    if (detect(g,p,sight,distance,bearing)) {
        g->flags |= DogDetected;
        if (g->flags & DogAlert) {
            g->targetX = p->pos.x;
            g->targetZ = p->pos.z;
        }
    } else g->flags &= ~DogDetected;
    switch (g->state) {
    case DogPatrol: patrol(g,p); break;
    case DogChase: chase(g,p,distance,bearing); break;
    case DogAttack: step.bite = leap(g,p,distance,bearing); break;
    case DogCircle: circle(g,p,distance); break;
    case DogRecoil:
        if (!(g->flags & DogPushed) && g->motion.anim.status == 2*DogIdle+1 && !randomBelow(8)) {
            g->state = DogPatrol;
            g->motion.anim.status = 2*DogWalk;
        }
        break;
    default: down(g,dt,&step); break;
    }
    bool jumping = g->motion.anim.status == 2*DogLeap+1;
    g->fall += jumping ? p->gravity/2 : p->gravity;
    if (g->flags & DogPushed) pushed(g,dt);
    else if (!jumping) g->heading = g->yaw;
    return step;
}
