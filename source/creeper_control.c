// SPDX-License-Identifier: GPL-3.0-only
// USA maps/common/characters/creeper.c, Creeper_Init through Creeper_ControlDamage.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "collision.h"
#include "creeper_control.h"
#include "enemy_internal.h"
#include "field_random.h"
#include "game_state.h"

static int randomBelow(int limit)
{
    return (fieldRandomNext(&enemyRandomState)>>17)%limit;
}

static void speed(Creeper *c, int target, int step)
{
    if (c->speed < target-step) c->speed += step;
    else if (c->speed > target+step) c->speed -= step;
    else c->speed = target;
}

static void turn(Creeper *c, int delta, int dt)
{
    c->yaw += delta > 0 ? dt/2 : -(dt/2);
}

void creeperInit(Creeper *c, CombatPoint position, int yaw, unsigned step, int difficulty)
{
    *c = (Creeper){.pos=position,.targetX=position.x,.targetZ=position.z,.yaw=yaw,.heading=yaw,
                   .health=200*4096,.state=BugIdle};
    if (step == 12 || step == 13) {
        c->flags |= BugLeader;
        c->homeX = position.x;
        c->homeZ = position.z;
    }
    if (step == 3 || step == 13) c->flags |= BugCalls;
    actorMotionStart(&c->anim,BugRest,94);
    int base = difficulty == DifficultyEasy ? 2867 : difficulty == DifficultyHard ? 4915 : 3686;
    c->limit = 2*(base+randomBelow(difficulty == DifficultyHard ? 1638 : 819));
}

// sharedFunc_800D7EE8_1_s02. A first hit selects one of two stun paths.
// Another hit during their opening keys switches to the matching one-shot
// clip without restarting its clock.
void creeperHurt(Creeper *c, CombatPoint player, CombatPoint impulse)
{
    c->sounds |= 1u<<BugPainSound;
    c->chirp = 0;
    impulse.x += (c->speed*sinLerp(c->heading*8))>>15;
    impulse.z += (c->speed*cosLerp(c->heading*8))>>15;
    c->speed = (enemyDistanceQ6(impulse.x,impulse.z)*4096)/3276;
    c->fall = (int64_t)impulse.y*4096/3276;
    c->heading = combatDirection(impulse.x,impulse.z)+randomBelow(256)-128;
    c->flags |= BugHit;
    unsigned clip = c->anim.status/2;
    c->health = 0;
    if (clip == BugStumble || clip == BugRoll) {
        unsigned next = clip == BugStumble ? BugStumbleOnce : BugRollOnce;
        c->lastStatus = 2*next+1;
        c->anim.status = 2*next+(c->anim.status&1);
    } else if (clip == BugStunned || clip == BugRolling) {
        c->anim.status = 2*(clip == BugStunned ? BugDeath : BugRollDeath);
        c->state = BugDying;
    } else {
        c->state = BugStun;
        c->health = 20*4096;
        int delta = enemyAngleDelta(combatDirection(player.x-c->pos.x,player.z-c->pos.z),c->yaw);
        c->anim.status = 2*(abs(delta)<682 ? BugStumble : BugRoll);
    }
}

static bool detect(const Creeper *c, const CreeperTarget *p, int delta, int distance)
{
    if ((p->noise>>1) > (distance>>8)) return true;
    bool dark = lightingDark(), lamp = lightingAllowsFlashlight();
    if (c->state == BugWalk && dark && !lamp) return false;
    int base = lamp ? (dark ? 3276 : 49152) : 16384;
    int step = lamp ? (dark ? 1638 : 32768) : 49152;
    int cone = 4096-2*abs(delta);
    int count = c->state == BugIdle || dark ? 2 : lamp ? 0 : 1;
    int scale = cone;
    while (count--) scale = (scale*cone)>>12;
    return distance <= base+((step*scale)>>12) && enemySightClear(c->pos,p->player,c->shape.aimY,lamp && !dark);
}

static void startWalk(Creeper *c)
{
    c->state = BugWalk;
    c->anim.status = 2*BugScuttle;
    c->timer = 2048;
    c->chirp = 0;
}

static void idle(Creeper *c, const CreeperTarget *p, CreeperStep *step, bool detected, bool answering)
{
    speed(c,0,4*p->dt);
    c->chirp += p->dt;
    if (detected) {
        c->detected = true;
        if (!randomBelow(8) && c->anim.status == 2*BugRest+1) {
            startWalk(c);
            return;
        }
    }
    if (c->flags & BugAlerted) startWalk(c);
    else if (c->flags & BugCalls) {
        if (c->flags & BugReply) {
            if (!randomBelow(8) && c->chirp > 2048 && c->chirp < 10240) {
                c->sounds |= 1u<<BugCallSound;
                c->chirp = 0;
                c->flags &= ~BugReply;
                step->reply = true;
            }
        } else if (!answering) {
            if (!randomBelow(512) && c->chirp > 16384) {
                c->sounds |= 1u<<BugCallSound;
                c->chirp = 0;
                step->call = true;
            } else if (!randomBelow(64) && c->chirp > 8192) {
                c->sounds |= 1u<<BugIdleSound;
                c->chirp = 3276+randomBelow(4096);
            }
        }
    }
}

static bool blocked(const Creeper *c, CombatPoint player)
{
    player.y = c->pos.y-409;
    return collisionBlocksLine(c->pos,player);
}

static void walk(Creeper *c, const CreeperTarget *p, int delta, int distance)
{
    int dt = p->dt;
    if (detect(c,p,delta,distance) || (c->flags & BugAlerted)) {
        c->targetX = p->player.x;
        c->targetZ = p->player.z;
        c->flags &= ~BugReturning;
    }
    int target = enemyDistanceQ6(c->targetX-c->pos.x,c->targetZ-c->pos.z);
    if (target < 4915 && !(c->flags & BugBit) && !blocked(c,p->player)) {
        if (distance > 4915) {
            if ((c->flags & BugLeader) && !(c->flags & BugReturning)) {
                c->flags |= BugReturning;
                c->targetX = c->homeX;
                c->targetZ = c->homeZ;
            } else {
                c->state = BugIdle;
                c->anim.status = 2*BugRest;
                c->timer = 0;
            }
        } else if (p->available && distance < 2048 && abs(delta) < 113) {
            c->state = BugAttack;
            c->anim.status = 2*BugWindup;
            c->timer = 0;
        } else {
            if (abs(delta) >= 1024) speed(c,0,4*dt);
            else speed(c,(c->limit*(1024-abs(delta)))>>10,3*dt/2);
            if (abs(delta) > dt/4+1 && randomBelow(8)) turn(c,delta,dt);
        }
        return;
    }
    speed(c,c->limit,3*dt/2);
    c->timer += dt;
    if ((abs(delta) > 113 && collisionBlocksLine(c->pos,enemyAhead(c->pos,c->angle,4096))) ||
        (!randomBelow(8) && c->timer > ((c->flags & BugBit) ? 8192 : 2048))) {
        if (c->timer > 8192) c->flags &= ~BugBit;
        c->angle = enemyHeading(p->index,p->player,c->pos,4915,c->targetX,c->targetZ,true);
        if (c->angle == 4096) c->angle = c->yaw;
        else c->timer = 0;
    }
    delta = enemyAngleDelta(c->angle,c->yaw);
    if (abs(delta) > dt/4+1) turn(c,delta,dt);
}

static void attack(Creeper *c, const CreeperTarget *p, CreeperStep *step, int delta, int distance)
{
    if (blocked(c,p->player)) {
        c->state = BugWalk;
        c->anim.status = 2*BugScuttle;
        return;
    }
    int dt = p->dt;
    int key = c->anim.time>>12;
    if (c->anim.status/2 == BugWindup || c->anim.status == 2*BugBite || (key >= 4 && key <= 7)) {
        if (distance < 1638) speed(c,0,16*dt);
        else speed(c,c->limit/2,6*dt);
        if (abs(delta) > dt/4+1) turn(c,delta,dt);
        else c->yaw += delta;
        return;
    }
    speed(c,0,2*dt);
    if (key == 9 || key == 10) {
        step->strike = true;
        if (!(c->flags & BugBit)) {
            c->sounds |= 1u<<BugAttackSound;
            c->flags |= BugBit;
        }
    } else if (c->anim.status/2 == BugScuttle) {
        c->state = BugWalk;
        c->timer = 0;
        c->angle = enemyHeading(p->index,p->player,c->pos,19660,p->player.x,p->player.z,false);
    }
}

static void stun(Creeper *c, CreeperStep *step, int rate, int dt)
{
    unsigned clip = c->anim.status/2;
    if (c->anim.status == 2*BugStumble+1) {
        int delta = enemyAngleDelta(c->heading+2048,c->yaw);
        if (delta) c->yaw += ((341*dt)>>12)*(delta > 0 ? 1 : -1);
        int key = c->anim.time>>12;
        int advance = (int64_t)rate*dt>>12;
        int distance = key >= 50 && key <= 59 ? advance/9 : (advance*409)/16384;
        step->x = distance*sinLerp((c->yaw+2048)*8)>>12;
        step->z = distance*cosLerp((c->yaw+2048)*8)>>12;
    }
    if (clip == BugDeath || clip == BugRollDeath || clip == BugDead || clip == BugRolledDead)
        c->state = BugDying;
}

CreeperStep creeperControl(Creeper *c, const CreeperTarget *p, int stunRate, bool answering)
{
    CreeperStep result = {0};
    int dx = p->player.x-c->pos.x, dz = p->player.z-c->pos.z;
    int delta = enemyAngleDelta(combatDirection(dx,dz),c->yaw);
    int distance = enemyDistanceQ6(dx,dz);
    switch (c->state) {
    case BugIdle: idle(c,p,&result,detect(c,p,delta,distance),answering); break;
    case BugWalk: walk(c,p,delta,distance); break;
    case BugAttack: attack(c,p,&result,delta,distance); break;
    case BugStun: stun(c,&result,stunRate,p->dt); break;
    case BugDying:
        if (!c->health && enemyGunTarget() != (int)p->index) c->health = -1;
        if (!c->speed && !(c->flags & BugAirborne)) c->flags |= BugSettled;
        break;
    }
    c->flags &= ~BugAlerted;
    // sharedFunc_800D983C_1_s02 applies gravity at one quarter strength.
    c->fall += (p->dt*98/10)>>2;
    if (c->flags & BugHit) speed(c,0,4*p->dt);
    else c->heading = c->yaw;
    c->yaw = enemyAngleDelta(c->yaw,0);
    return result;
}
