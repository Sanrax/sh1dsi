// SPDX-License-Identifier: GPL-3.0-only
// AirScreamer_ControlUpdate and MAP2_S00 controls 2..45, adapted from
// maps/common/characters/air_screamer.c at ecbb0d8e. Control and step
// numbers follow the original dispatch table at 0x800EE9F4.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "air_navigation.h"
#include "enemy_internal.h"

#define ACTIVE(clip) (2*(clip)+1)
#define BLEND(clip) (2*(clip))

enum { HitNone, HitRecoil, HitRear, HitStun, HitKill };

static int mul(int x, int y) { return (int)(((int64_t)x*y)>>12); }

static int healthRatio(const AirScreamer *a) { return (int32_t)((uint32_t)a->health<<12)/(380*4096); }

static bool chance(int limit) { return airRandom() < limit; }

static bool outside(int value, int range)
{
    return (unsigned)(value+range) > 2u*range; // Math_CheckSignedRange
}

static int wrap(int angle) { return enemyAngleDelta(angle,0); }

static void enter(AirScreamer *a, int state)
{
    a->state = state;
    a->step = 0;
}

// AirScreamer_DamageTake. Reactions are selected at the end of each
// control, so a hit can interrupt an animation requested this tick.
static int takeDamage(AirControl *c, int scale)
{
    AirScreamer *a = c->actor;
    int damage = a->damage;
    if (a->mode == 3) {
        if (a->weapon == AirPipeTap) damage += damage/2;
        if (a->weapon == AirHeavyShot) damage /= 2;
    }
    if (a->health > 0) {
        if (a->anim.status == ACTIVE(AirInjured)) a->health = combatRemainingHealth(a->health,c->player->dt*10);
        a->damage = 0;
        damage = mul(damage,scale);
        a->health = combatRemainingHealth(a->health,damage);
    }
    if (damage <= 0 && a->health > 0) return HitNone;
    if (a->health <= 120*4096) return damage > 5*4096 ? HitKill : HitStun;
    bool strike = a->weapon == AirBlunt || a->weapon == AirPipeTap;
    if (a->mode != 3 && strike && outside(wrap(c->player->yaw-a->rotation.y),1365)) return HitRear;
    return damage > (a->mode == 3 ? 45 : 20)*4096 || a->weapon == AirSlash ? HitRecoil : HitNone;
}

static bool interrupted(AirControl *c, int scale)
{
    AirScreamer *a = c->actor;
    int hit = takeDamage(c,scale);
    if (hit == HitNone) return false;
    bool stun = hit >= HitStun;
    if (a->state < 18) enter(a,stun ? 17 : 16);
    else if (a->state < 33) enter(a,stun ? 32 : hit == HitRear ? 30 : 29);
    else enter(a,stun ? 45 : 44);
    a->flags |= 1<<(stun && a->health <= 0 ? 6 : 3);
    return true;
}

// sharedFunc_800D5F00. A grounded bird settles towards the lowest of
// eight nearby floor samples before leaving a corpse.
static bool settled(AirControl *c)
{
    AirScreamer *a = c->actor;
    int floor = collisionFloor(a->pos.x,a->pos.z).height;
    if (a->speed || a->pos.y < floor || a->fall < 0 || a->rotationSpeed.x ||
        a->rotationSpeed.y || a->rotationSpeed.z || a->bendSpeed || a->recoil) return false;
    int low = floor+128, count = 0, directions[8];
    for (int i = 0; i < 8; i++) {
        int h = collisionFloor(a->pos.x+(sinLerp(i*4096)>>3),a->pos.z+(cosLerp(i*4096)>>3)).height;
        if (h > low) {
            count = 0;
            low = h;
        }
        if (h == low) directions[count++] = i;
    }
    if (!count) return true;
    int angle = directions[(airRandom()*count)>>12]*4096;
    c->flight->flags |= 1<<29;
    int step = c->player->dt/2;
    collisionMoveFlying(&a->pos.x,&a->pos.z,mul(step,sinLerp(angle)),mul(step,cosLerp(angle)),a->pos.y,0);
    a->pos.y = a->pos.y+step < floor ? a->pos.y+step : floor;
    return false;
}

static void control2(AirControl *c)
{
    AirScreamer *a = c->actor;
    int status = a->anim.status;
    airSteer(c,StandStill,0,0);
    switch (a->step) {
    case 0: {
        bool still = settled(c);
        Floor floor = collisionFloor(a->pos.x,a->pos.z);
        if (a->pos.y >= 8*4096 || (floor.type == 7 && a->pos.y >= floor.height)) {
            takeDamage(c,0);
            c->splash = a->pos.y < 8*4096;
            a->pos.x = c->player->pos.x+100*4096;
            a->pos.z = c->player->pos.z+100*4096;
            c->persist = airKeepDefeat(a);
        } else if (a->health <= 0) {
            takeDamage(c,0);
            if (status == ACTIVE(AirStun) && still) {
                a->health = -1;
                c->blood = true;
                a->step = 1;
                c->persist = airKeepDefeat(a);
            }
        } else {
            a->down = true;
            if (takeDamage(c,4096) == HitKill) {
                if (a->health <= 0) {
                    a->anim.status = BLEND(AirDeath);
                    a->flags |= 1<<6;
                } else {
                    a->anim.status = BLEND(AirDeathThroes);
                    a->step = 2;
                    a->flags |= 1<<3;
                }
            }
        }
        break;
    }
    case 1: takeDamage(c,0); break;
    case 2:
        takeDamage(c,2048);
        if (status/2 != AirDeathThroes) a->step = 0;
        break;
    }
}

// Controls 12, 25 and 40 share attack entry, contact and recovery.
static void attack(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool glide = a->state == 40, hover = a->state == 25;
    int status = a->anim.status;
    int clip = glide ? AirGlideScratch : hover ? AirHoverBite : AirStandBite;
    bool idle = glide ? status == ACTIVE(AirGlide) : hover ? status == ACTIVE(AirHover) :
                status == ACTIVE(AirWalk) || status == ACTIVE(AirIdle);
    bool done = false, contact = false;
    switch (a->step) {
    case 0: case 1:
        a->step = idle ? 2 : 1;
        if (idle) a->anim.status = BLEND(clip);
        break;
    case 2:
        if (status == ACTIVE(clip)) {
            a->step = 3;
            a->flags |= 1<<5;
        }
        break;
    case 3:
        done = idle;
        if (!idle && a->hitFlags == -1) {
            done = contact = true;
            a->step = 4;
        }
        break;
    case 4: done = contact = idle; break;
    }
    if (hover) airApproach(c,true);
    if (glide) airIntercept(c);
    airSteer(c,glide ? GlideTurn : hover ? HoverTurn : StandTurn,0,0);
    if (interrupted(c,4915) || !done) return;
    if (glide) {
        if (a->pattern == 5 && contact) {
            a->pattern = 1;
            enter(a,42);
        } else enter(a,39);
        return;
    }
    bool withdraw;
    if (a->pattern == 3) {
        a->pattern = 2;
        withdraw = contact && chance(2048);
    } else withdraw = contact || chance(2048);
    enter(a,(hover ? 23 : 10)+withdraw);
}

// Ground, hover and glide controls share the same reaction key boundaries.
static bool reaction(AirScreamer *a, int clip, int firstStep)
{
    int status = a->anim.status;
    a->hit = true;
    switch (a->step-firstStep) {
    case 0:
        if (status&1) {
            a->anim.status = BLEND(clip);
            a->step++;
        }
        break;
    case 1:
        if (status != BLEND(clip)) {
            a->step++;
            a->flags |= 1<<3;
        }
        break;
    case 2: return status != ACTIVE(clip);
    }
    return false;
}

// Controls 17, 32 and 45.
static void knockdown(AirControl *c)
{
    AirScreamer *a = c->actor;
    int clip = AirStandFall;
    AirDrive drive = StandDrop;
    if (a->state == 32) {
        unsigned status = a->anim.status;
        bool injured = a->step ? status/2 == AirInjuredFall :
                       status == ACTIVE(AirInjured) || status == ACTIVE(AirInjuredBite);
        clip = injured ? AirInjuredFall : AirHoverFall;
        drive = HoverDrop;
    } else if (a->state == 45) {
        clip = AirGlideFall;
        drive = airPosture(a) == 3 ? GlideDrop : StandStill;
    }
    bool down = reaction(a,clip,0);
    airSteer(c,drive,0,0);
    takeDamage(c,2457);
    if (down) {
        enter(a,2);
        a->pattern = 1;
    }
}

// Controls 16, 29 and 44. Preserve the different comparisons at equal
// health and the conditional second random draw when choosing a pattern.
static void recoil(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool stand = a->state == 16, hover = a->state == 29;
    bool seen = c->senses.detected & 4;
    if (stand && !a->step) {
        if (seen) airApproach(c,false);
        else {
            airAhead(c,false,16384,airBearing(&a->pos,&c->player->pos));
            a->headTarget = a->target;
        }
        a->step++;
    }
    bool done = reaction(a,stand ? AirStandRecoil : hover ? AirHoverRecoil : AirGlideRecoil,stand);
    airSteer(c,stand ? StandStrike : hover ? HoverStrike : GlideStrike,0,0);
    int hit = takeDamage(c,2457);
    if (hit >= HitStun) {
        enter(a,stand ? 17 : hover ? 32 : 45);
        a->flags |= 1<<(a->health <= 0 ? 6 : 3);
        return;
    }
    if (hover && hit == HitRear) {
        enter(a,30);
        a->flags |= 1<<3;
        return;
    }
    if (!done) return;
    int retreat = stand ? 14 : hover ? 27 : 42;
    int pursue = stand ? 7 : hover ? 21 : 36;
    int bias = a->side ? 409 : 0;
    if (a->mode == 3) c->summon = airRandom() <= 2867;
    int threshold = healthRatio(a)+2*bias;
    if (seen) {
        if (a->pattern == 5) {
            enter(a,retreat);
            if (chance(threshold)) a->pattern = 3;
        } else {
            enter(a,stand ? 10 : hover ? 23 : 38);
            a->pattern = airRandom() <= threshold ? 3 : 5;
        }
        return;
    }
    switch (a->pattern) {
    case 3:
        enter(a,stand ? 13 : hover ? 26 : 41);
        if (chance(2048-3*bias)) a->pattern = 2;
        break;
    case 2:
        enter(a,pursue);
        if (airRandom() > threshold) a->pattern = 5;
        else if (chance(1228+3*bias)) a->pattern = 3;
        break;
    case 5:
        enter(a,retreat);
        if (chance(healthRatio(a))) a->pattern = 3;
        break;
    case 1: case 4:
        enter(a,chance(819+5*bias) ? pursue : retreat);
        a->pattern = chance(2048+3*bias) ? 2 : 5;
        break;
    default:
        if (a->mode == 3) bias = 4096;
        enter(a,chance(1638+3*bias) ? pursue : retreat);
        a->pattern = chance(2457+2*bias) ? 2 : 5;
        break;
    }
}

static bool grounded(int status)
{
    return status == ACTIVE(AirWalk) || status == ACTIVE(AirIdle);
}

static void control3(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool alert;
    if (a->step == 0) {
        airAhead(c,false,409, a->rotation.y);
        a->step = 1;
    }
    airSteer(c,StandWatch,0,0);
    if (interrupted(c,4096)) return;
    if (c->senses.detected & (1 << 2)) {
        if (!a->pattern) {
            alert = airThreat(a,c->player) >= 8192;
        } else {
            alert = true;
        }
        if (alert) {
            enter(a,10);
            a->hit = true;
            a->flags |= (1<<4);
        }
    } else {
        if (a->flags < 0) enter(a,7);
    }
}

static void control4(AirControl *c)
{
    AirScreamer *a = c->actor;
    int targetDistance;
    int targetAngle;
    int exit;
    int status = a->anim.status;
    int next = 0;
    bool initial = false;
    int posture = airPosture(a);
    switch (a->step) {
        case 64:
            airPlace(c,64);
            a->step = 1;
            break;
        case 0:
            airAhead(c,false,16384, a->rotation.y);
            airAround(c,false,a->target, 12288);
            a->step = 1;
            break;
        case 1:
            initial = true;
            a->timer = 32768;
            a->step = 2;
            // fall through
        case 2:
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            exit = airWalkExit(c);
            if (exit == 1) {
                a->step = 3;
            } else if (exit == 2) {
                a->step = 5;
            } else if ((targetDistance < 4096 && (targetAngle > -57 && targetAngle < 57)) || a->flags < 0) {
                a->step = 0;
            } else if (!a->timer) {
                a->step = 1;
            } else if (initial) {
                if (airCanGlide(c) && targetDistance > 24576) {
                    a->step = 5;
                } else if (airCanRise(c)) {
                    if (targetDistance >= 6144 || airRandom() >= 2048) {
                        if (outside(a->target.y - a->pos.y, 4096)) a->step = 3;
                    } else {
                        a->step = 3;
                    }
                }
            }
            break;
        case 3:
            if (grounded(status)) {
                next = 1;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 4;
            }
            break;
        case 4: next = 1; break;
        case 5:
            if (grounded(status)) {
                next = 2;
                a->anim.status = BLEND(AirLaunch);
                a->step = 6;
            }
            break;
        case 6: next = 2; break;
    }
    airSteer(c,StandAdvance,false,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (c->senses.detected) enter(a,6);
            break;
        case 1:
            if (posture == 2) enter(a,c->senses.detected ? 20 : 18);
            break;
        case 2:
            if (posture == 3) enter(a,c->senses.detected ? 35 : 33);
            break;
    }
}

static void control5(AirControl *c)
{
    AirScreamer *a = c->actor;
    int targetAngle;
    int targetDistance;
    int exit;
    int status = a->anim.status;
    int next = 0;
    bool initial = false;
    int posture = airPosture(a);
    switch (a->step) {
        case 0:
            airPatrol(c,1);
            a->step = 1;
            break;
        case 1:
            initial = true;
            a->timer = 24576;
            a->step = 2;
            // fall through
        case 2:
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            exit = airWalkExit(c);
            if (exit == 1) {
                a->step = 3;
            } else if (exit == 2) {
                a->step = 5;
            } else if ((targetDistance < 2048 && (targetAngle >= -56 && targetAngle <= 56)) || (a->flags < 0)) {
                a->step = 0;
            } else if (!a->timer) {
                a->step = 1;
            } else if (initial) {
                if (airCanGlide(c) && targetDistance > 24576) {
                    a->step = 5;
                } else if (airCanRise(c)) {
                    if (outside(a->target.y - a->pos.y, 4096)) a->step = 3;
                }
            }
            break;
        case 3:
            if (grounded(status)) {
                next = 1;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 4;
            }
            break;
        case 4: next = 1; break;
        case 5:
            if (grounded(status)) {
                next = 2;
                a->anim.status = BLEND(AirLaunch);
                a->step = 6;
            }
            break;
        case 6: next = 2; break;
    }
    airSteer(c,StandAdvance,false,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (c->senses.detected) enter(a,6);
            break;
        case 1:
            if (posture == 2) enter(a,c->senses.detected ? 20 : 19);
            break;
        case 2:
            if (posture == 3) enter(a,c->senses.detected ? 35 : 34);
            break;
    }
}

static void control6(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool heard = c->senses.detected & 1;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int status = a->anim.status;
    int next = 0;
    bool initial = false;
    int posture = airPosture(a);
    int noise = c->senses.noise;
    switch (a->step) {
        case 0:
            a->timer = 24576;
            // fall through
        case 1:
            airAround(c,false,a->headTarget, 6144);
            if (!airCanRise(c)) {
                a->step = 2;
            } else if (airRandom() >= 1228) {
                a->step = 2;
            } else {
                a->step = 4;
            }
            break;
        case 2:
            initial = true;
            // fall through
        case 3:
            if (airWalkExit(c)) {
                a->step = 4;
                break;
            }
            if (airDistance(&a->pos, &a->target) < 4096) {
                a->step = 1;
            } else if (!a->timer) {
                if (initial) next = 1;
                a->step = 0;
            } else if (heard || aware || seen) {
                a->step = 3;
                next = 0;
                if (noise > 32) {
                    int error = wrap(airBearing(&a->pos, &a->headTarget) - a->rotation.y);
                    airAhead(c,false,6144, (error / 4) + a->rotation.y);
                    a->timer = 24576;
                }
            }
            break;
        case 4:
            if (grounded(status)) {
                next = 2;
                a->anim.status = BLEND(AirTakeOff);
                a->step = seen || aware ? 7 : 6;
            } else if (seen || aware) {
                a->step = 5;
            }
            break;
        case 5:
            if (grounded(status)) {
                next = 3;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 7;
            }
            break;
        case 6:
            if (seen || aware) {
                next = 3;
                a->step = 7;
            } else {
                next = 2;
            }
            break;
        case 7: next = 3; break;
    }
    airSteer(c,StandAdvance,false,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
            if (seen || aware) {
                enter(a,7);
            } else if (next == 1 && chance(2048)) {
                int randVal = airRandom();
                int bias = 0;
                if (a->pattern == 1) bias = 409;
                if (randVal < 2867 - (bias * 2)) enter(a,15);
            }
            break;
        case 2:
            if (posture == 2) enter(a,20);
            break;
        case 3:
            if (posture == 2) enter(a,21);
            break;
    }
}

static void control7(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool heard = c->senses.detected & 1;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int status = a->anim.status;
    int next = 0;
    bool initial = false;
    int posture = airPosture(a);
    int noise = c->senses.noise;
    switch (a->step) {
        case 0:
            a->timer = 24576;
            // fall through
        case 1:
            airAround(c,false,a->headTarget, 8192);
            if (!airCanRise(c)) {
                a->step = 2;
            } else if (airRandom() >= 2048) {
                a->step = 2;
            } else {
                a->step = 4;
            }
            break;
        case 2:
            initial = true;
            // fall through
        case 3:
            if (airWalkExit(c)) {
                a->step = 4;
                break;
            }
            if (airDistance(&a->pos, &a->target) < 4096) {
                a->step = 1;
            } else if (!a->timer) {
                if (initial) next = 1;
                a->step = 0;
            } else if (seen || heard || aware) {
                a->step = 3;
                if (noise > 32) {
                    int error = wrap(airBearing(&a->pos, &a->headTarget) - a->rotation.y);
                    airAhead(c,false,6144, (error / 4) + a->rotation.y);
                    a->timer = 24576;
                }
            }
            break;
        case 4:
            if (grounded(status)) {
                next = 2;
                a->anim.status = BLEND(AirTakeOff);
                a->step = aware || heard ? 7 : 6;
            } else if (seen || aware || heard) {
                a->step = 5;
            }
            break;
        case 5:
            if (grounded(status)) {
                next = 3;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 7;
            }
            break;
        case 6:
            if (seen || aware || heard) {
                next = 3;
                a->step = 7;
            } else {
                next = 2;
            }
            break;
        case 7: next = 3; break;
    }
    airSteer(c,StandAdvance,false,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
            if (seen) {
                enter(a,8);
            } else if (next == 1) {
                int randVal = airRandom();
                int bias = 0;
                if (a->pattern == 1) bias = 409;
                if (randVal < 2867 - (bias * 2)) enter(a,6);
            }
            break;
        case 2:
            if (posture == 2) enter(a,!seen ? 20 : 22);
            break;
        case 3:
            if (posture == 2) enter(a,seen ? 22 : 21);
            break;
    }
}

static void control8(AirControl *c)
{
    AirScreamer *a = c->actor;
    int attackChance;
    int retreatChance;
    int status = a->anim.status;
    int next = 0;
    int bias = 0;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    int bearing = c->senses.bearing;
    bool seen = c->senses.detected & 4;
    if (a->side) bias = 409;
    int exit = airWalkExit(c);
    int drive = 0;
    switch (a->step) {
        case 0:
            next = 1;
            a->timer = 8192;
            a->hit = true;
            // fall through
        case 1:
            airAhead(c,false,distance / 2, bearing);
            if (!airCanRise(c) || airRandom() >= 1228) {
                a->step = chance(819 + (bias * 2)) ? 2 : 3;
            } else {
                a->step = 4;
            }
            break;
        case 2:
            drive = 1;
            if (exit != 0) {
                a->step = 4;
            } else if (a->timer) {
                if (airDistance(&a->pos, &a->target) < 4096) a->step = 1;
            } else {
                a->step = 0;
            }
            break;
        case 3:
            airAhead(c,false,distance / 2, bearing);
            if (exit != 0) {
                a->step = 4;
            } else if (!a->timer) {
                a->step = 0;
            } else if (wrap(bearing - a->rotation.y) >= -113 && wrap(bearing - a->rotation.y) < 113) {
                drive = 2;
            }
            break;
        case 4:
            if (grounded(status)) {
                next = 2;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 5;
            }
            break;
        case 5: next = 2; break;
    }
    switch (drive) {
        case 1:
            airSteer(c,StandAdvance,false,0);
            break;
        case 2:
            airSteer(c,StandWatch,0,0);
            break;
        default:
            airSteer(c,StandPivot,0,0);
            break;
    }
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!seen) enter(a,7);
            break;
        case 1:
            attackChance = airAttackChance(c,distance);
            retreatChance = airRetreatChance(c,distance);
            if (chance(attackChance)) {
                if (a->mode == 3) c->summon = airRandom() <= 2457;
                enter(a,10);
                a->flags |= (1<<4);
            } else if (chance(retreatChance)) {
                enter(a,14);
                a->flags |= (1<<4);
            }
            break;
        case 2:
            if (posture == next) enter(a,22);
            break;
    }
}

static void control9(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool alert;
    int interval;
    bool expired = false;
    int status = a->anim.status;
    switch (a->step) {
        case 0:
            airAhead(c,false,409, a->rotation.y);
            a->step = 7;
            a->timer = 229376;
            break;
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            if (!a->timer) {
                expired = true;
            } else if (((a->step - 1) * 32768) >= a->timer && status == ACTIVE(AirBiteEnd)) {
                a->anim.status = BLEND(AirBiteStart);
                a->step = 8;
                a->flags |= (1<<2);
            }
            break;
        case 8:
            a->timer += c->player->dt;
            if (status == ACTIVE(AirBiteEnd)) {
                interval = airRandom() * 12;
                if (interval < a->timer) {
                    a->timer -= interval;
                } else {
                    a->timer = 0;
                }
                a->step = (a->timer / 32768) + 1;
            }
            break;
    }
    airSteer(c,StandWatch,0,0);
    if (interrupted(c,4096)) return;
    switch (expired) {
        case 0:
            if ((status&1)) {
                if (c->senses.detected & (1 << 2)) {
                    if (!a->pattern) {
                        alert = airThreat(a,c->player) >= 8192;
                    } else {
                        alert = true;
                    }
                    if (alert) {
                        a->anim.status = BLEND(AirIdle);
                        enter(a,10);
                        a->hit = true;
                        a->flags |= (1<<4);
                        a->pattern = 3;
                    }
                } else if (a->flags < 0 || (c->senses.detected & (1 << 1)) || c->senses.noise > 40960) {
                    a->anim.status = BLEND(AirIdle);
                    enter(a,7);
                    a->pattern = 3;
                }
            }
            break;
        case 1:
            a->anim.status = BLEND(AirIdle);
            enter(a,15);
            c->persist = airKeepDefeat(a);
            break;
    }
}

static void control10(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool seen = c->senses.detected & 4;
    int height;
    int playerTop;
    int targetDistance;
    int exit;
    int playerPosY;
    int targetAngle;
    int range;
    int biteY;
    int status = a->anim.status;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    airApproach(c,false);
    int next = 0;
    switch (a->step) {
        case 0:
            range = distance + (airRandom() * 4);
            if (airCanGlide(c) && range > 32768) {
                a->step = 4;
            } else if (!airCanRise(c) || (range <= 16384 && airRandom() >= 2048)) {
                a->step = 1;
            } else {
                a->step = 2;
            }
            a->timer = 16384;
            break;
        case 1:
            exit = airWalkExit(c);
            range = 2457;
            targetDistance = airDistance(&a->pos, &a->target);
            if (exit == 1) {
                a->step = 2;
            } else if (exit == 2) {
                a->step = 4;
            } else if (targetDistance < 4505) {
                biteY = a->pos.y + a->top + 409;
                playerPosY = c->player->pos.y;
                height = c->player->height;
                playerTop = c->player->top;
                targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
                if (airCanRise(c)) {
                    if ((playerPosY + height) < biteY || biteY < (playerPosY + playerTop)) {
                        a->step = 2;
                        break;
                    }
                }
                if (targetDistance < range) if (targetAngle > -0x101 && targetAngle < 0x100) next = 1;
            } else if (!a->timer) {
                a->step = 0;
            }
            break;
        case 2:
            if (grounded(status)) {
                next = 2;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 3;
            }
            break;
        case 3: next = 2; break;
        case 4:
            if (grounded(status)) {
                next = 3;
                a->anim.status = BLEND(AirLaunch);
                a->step = 5;
            }
            break;
        case 5: next = 3; break;
    }
    airSteer(c,StandAdvance,1,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!airFarFromHome(a)) {
                if (!seen) enter(a,13);
            } else {
                enter(a,14);
            }
            break;
        case 1:
            if (c->player->available) {
                if (grounded(status)) enter(a,12);
            } else {
                enter(a,11);
            }
            break;
        case 2:
            if (posture == 2) enter(a,23);
            break;
        case 3:
            if (posture == 3) enter(a,38);
            break;
    }
}

static void control11(AirControl *c)
{
    AirScreamer *a = c->actor;
    int status = a->anim.status;
    int posture = airPosture(a);
    int next = 0;
    bool seen = c->senses.detected & 4;
    unsigned stateStep = a->step;
    int distance = c->senses.distance;
    switch (stateStep) {
        case 0:
            if (!airCanRise(c) || airRandom() >= 2867) {
                a->timer = 8192;
                a->step = 1;
            } else {
                a->step = 2;
            }
            break;
        case 1:
            if (airWalkExit(c)) a->step = 2;
            break;
        case 2:
            if (grounded(status)) {
                next = 1;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 3;
            }
            break;
        case 3: next = 1; break;
    }
    airFollow(c,false);
    airSteer(c,StandBack,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!a->timer || distance > 8192) enter(a,!seen ? 13 : 10);
            break;
        case 1:
            if (posture == 2) enter(a,seen ? 24 : 26);
            break;
        default:
            return;
    }
}

static void control13(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    switch (a->step) {
        case 0:
            airFollow(c,false);
            // fall through
        case 1:
            a->timer = 16384;
            a->step = airCanRise(c) && chance(1638) ? 3 : 2;
            break;
        case 2:
            if (airWalkExit(c)) {
                a->step = 3;
                break;
            }
            if (airDistance(&a->pos, &a->target) < 2048) {
                airAround(c,false,a->headTarget, 8192);
            } else if (!a->timer) {
                airAround(c,false,a->headTarget, 8192);
                a->step = 1;
            }
            break;
        case 3:
            if (grounded(status)) {
                next = 1;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 4;
            }
            break;
        case 4: next = 1; break;
    }
    airSteer(c,StandAdvance,false,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!airFarFromHome(a)) {
                if (!seen) {
                    if (!a->timer && !aware && chance(2048)) enter(a,7);
                } else {
                    enter(a,10);
                }
            } else {
                enter(a,14);
            }
            break;
        case 1:
            if (posture == 2) enter(a,seen ? 23 : 26);
            break;
    }
}

static void control14(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool seen = c->senses.detected & 4;
    int val2_0 = 8192;
    int angleDelta;
    int exit;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    int bearing = c->senses.bearing;
    int targetDistance = airDistance(&a->pos, &a->target);
    bool closer = 0;
    switch (a->step) {
        case 0:
            closer = airEvade(c);
            targetDistance = airDistance(&a->pos, &a->target);
            angleDelta = wrap(bearing - a->rotation.y);
            if (airCanGlide(c) && (outside(angleDelta, 1365) || (distance < 20480 && outside(angleDelta, 682)))) {
                a->step = 4;
            } else if (!airCanRise(c) || (distance >= val2_0 && airRandom() >= 1638)) {
                a->timer = 8192;
                a->step = 1;
            } else {
                exit = 1;
                a->step = exit * 2;
            }
            break;
        case 1:
            exit = airWalkExit(c);
            if (exit == 1) {
                a->step = exit * 2;
            } else if (exit == 2) {
                a->step = 4;
            } else if (targetDistance < 8192 || (a->flags < 0)) {
                closer = airEvade(c);
            } else if (!a->timer) {
                a->step = 0;
            }
            break;
        case 2:
            if (grounded(status)) {
                next = 1;
                a->anim.status = BLEND(AirTakeOff);
                a->step = 3;
            }
            break;
        case 3: next = 1; break;
        case 4:
            if (grounded(status)) {
                next = 2;
                a->anim.status = BLEND(AirLaunch);
                a->step = 5;
            }
            break;
        case 5: next = 2; break;
    }
    airSteer(c,StandAdvance,true,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            targetDistance = airDistance(&a->pos, &a->target);
            if (closer || (((seen && distance < 61440) || distance < 16384) && targetDistance < 6144)) {
                enter(a,10);
                a->pattern = 3;
                a->flags |= (1<<4);
            } else if (distance > 122880 && targetDistance < 4096) {
                enter(a,7);
            }
            break;
        case 1:
            if (posture == 2) enter(a,27);
            break;
        case 2:
            if (posture == 3) enter(a,42);
            break;
    }
}

static void control15(AirControl *c)
{
    AirScreamer *a = c->actor;
    airAhead(c,false,2048, a->rotation.y);
    airSteer(c,StandWatch,0,0);
    a->hit = false;
    if (interrupted(c,4096)) return;
    switch (a->mode) {
        case 0: enter(a,4); break;
        case 1: enter(a,5); break;
        case 3: enter(a,5); break;
    }
}

static void control18(AirControl *c)
{
    AirScreamer *a = c->actor;
    int targetDistance;
    int targetAngle;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    bool initial = false;
    bool landed = airLanded(c);
    switch (a->step) {
        case 64:
            airPlace(c,64);
            a->step = 1;
            break;
        case 0:
            airAhead(c,true,20480, a->rotation.y);
            airAround(c,true,a->target, 16384);
            a->step = 1;
            break;
        case 1:
            initial = true;
            a->timer = 24576;
            a->step = 2;
            // fall through
        case 2:
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            if (!landed) {
                if ((targetDistance < 4096 && (targetAngle >= -56 && targetAngle <= 56)) || (a->flags < 0)) {
                    a->step = 0;
                } else {
                    if (!a->timer) {
                        a->step = 1;
                    } else if (initial) {
                        if (airCanGlide(c) && targetDistance > 28672) {
                            a->step = 5;
                        } else if (airCanLand(a) && targetDistance < 12288 && chance(2867)) {
                            a->step = 3;
                        }
                    }
                }
            } else {
                a->step = 3;
            }
            break;
        case 3:
            if (status == ACTIVE(AirHover)) {
                next = 1;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 4;
            }
            break;
        case 4: next = 1; break;
        case 5:
            if (status == ACTIVE(AirHover)) {
                next = 2;
                a->anim.status = BLEND(AirHoverToGlide);
                a->step = 6;
            }
            break;
        case 6: next = 2; break;
    }
    airSteer(c,HoverAdvance,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if ((c->senses.detected) != 0) enter(a,20);
            break;
        case 1:
            if (grounded(status)) {
                enter(a,(c->senses.detected) == 0 ? 4 : 6);
                break;
            }
            if (airFloored(a) != false) a->anim.status = BLEND(AirIdle);
            break;
        case 2:
            if (posture == 3) enter(a,(c->senses.detected) == 0 ? 33 : 35);
            break;
    }
}

static void control19(AirControl *c)
{
    AirScreamer *a = c->actor;
    int targetDistance;
    int targetAngle;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    bool initial = false;
    bool landed = airLanded(c);
    switch (a->step) {
        case 0:
            airPatrol(c,2);
            a->step = 1;
            break;
        case 1:
            initial = true;
            a->timer = 24576;
            a->step = 2;
            // fall through
        case 2:
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            if (!landed) {
                if ((targetDistance < 2048 && (targetAngle >= -56 && targetAngle <= 56)) || (a->flags < 0)) {
                    a->step = 0;
                } else if (!a->timer) {
                    a->step = 1;
                } else if (initial) {
                    if (airCanGlide(c) && targetDistance > 24576) {
                        a->step = 5;
                    } else if (airCanLand(a) && targetDistance < 8192 && chance(2048)) {
                        a->step = 3;
                    }
                }
            } else {
                a->step = 3;
            }
            break;
        case 3:
            if (status == ACTIVE(AirHover)) {
                next = 1;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 4;
            }
            break;
        case 4: next = 1; break;
        case 5:
            if (status == ACTIVE(AirHover)) {
                next = 2;
                a->anim.status = BLEND(AirLaunch);
                a->step = 6;
            }
            break;
        case 6: next = 2; break;
    }
    airSteer(c,HoverAdvance,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (c->senses.detected) enter(a,20);
            break;
        case 1:
            if (grounded(status)) {
                enter(a,c->senses.detected ? 6 : 5);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
        case 2:
            if (posture == 3) enter(a,c->senses.detected ? 35 : 34);
            break;
    }
}

static void control20(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool heard = c->senses.detected & 1;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int next;
    int roll;
    int bias;
    int error;
    int status = a->anim.status;
    int noise = c->senses.noise;
    bool landed = airLanded(c);
    bool initial = false;
    next = 0;
    switch (a->step) {
        case 0:
            a->timer = 24576;
            // fall through
        case 1:
            airAround(c,true,a->headTarget, 6144);
            a->step = !airCanLand(a) || airRandom() >= 819 ? 2 : 4;
            break;
        case 2:
            initial = true;
            // fall through
        case 3:
            if (landed) {
                a->step = 4;
                break;
            }
            if (airDistance(&a->pos, &a->target) < 4096) {
                a->step = 1;
            } else if (!a->timer) {
                if (initial) next = 1;
                a->step = 0;
            } else if (heard || aware || seen) {
                a->step = 3;
                if (noise > (32)) {
                    error = airBearing(&a->pos, &a->headTarget) - a->rotation.y;
                    error = wrap(error);
                    if (error < 0) error += 3;
                    airAhead(c,true,6144, (error >> 2) + a->rotation.y);
                    a->timer = 24576;
                }
            }
            break;
        case 4:
            if (status == ACTIVE(AirHover)) {
                next = 2;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = seen || aware ? 7 : 6;
            } else if (seen || aware) {
                a->step = 5;
            }
            break;
        case 5:
            if (status == ACTIVE(AirHover)) {
                next = 3;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 7;
            }
            break;
        case 6:
            next = 3;
            if (seen || aware) {
                a->step = 7;
            } else {
                next = 2;
            }
            break;
        case 7: next = 3; break;
    }
    airSteer(c,HoverAdvance,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
            if (!seen && !aware) {
                if (next == 1) {
                    roll = airRandom();
                    bias = 0;
                    if (a->pattern == (unsigned)next) bias = 409;
                    if (roll < (2867 - (bias * 2))) enter(a,28);
                }
            } else {
                enter(a,21);
            }
            break;
        case 2:
            if (grounded(status)) {
                enter(a,6);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
        case 3:
            if (grounded(status)) {
                enter(a,7);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
    }
}

static void control21(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool heard = c->senses.detected & 1;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int roll;
    int bias;
    int error;
    int next = 0;
    bool initial = false;
    int status = a->anim.status;
    int noise = c->senses.noise;
    bool landed = airLanded(c);
    switch (a->step) {
        case 0:
            a->timer = 24576;
            // fall through
        case 1:
            airAround(c,true,a->headTarget, 8192);
            a->step = !airCanLand(a) || airRandom() >= 409 ? 2 : 4;
            break;
        case 2:
            initial = true;
            // fall through
        case 3:
            if (landed) {
                a->step = 4;
                break;
            }
            if (airDistance(&a->pos, &a->target) < 4096) {
                if (initial) next = 1;
                a->step = 1;
            } else if (!a->timer) {
                a->step = 0;
            } else if (seen || heard || aware) {
                a->step = 3;
                if (noise > (32)) {
                    error = airBearing(&a->pos, &a->headTarget) - a->rotation.y;
                    error = wrap(error);
                    if (error < 0) error += 3;
                    airAhead(c,true,8192, (error >> 2) + a->rotation.y);
                    a->timer = 24576;
                }
            }
            break;
        case 4:
            if (status == ACTIVE(AirHover)) {
                next = 2;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = aware || heard ? 7 : 6;
            } else if (seen || aware || heard) {
                a->step = 5;
            }
            break;
        case 5:
            if (status == ACTIVE(AirHover)) {
                next = 3;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 7;
            }
            break;
        case 6:
            next = 3;
            if (seen || aware || heard) {
                a->step = 7;
            } else {
                next = 2;
            }
            break;
        case 7: next = 3; break;
    }
    airSteer(c,HoverAdvance,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
            if (!seen) {
                if (next == 1) {
                    roll = airRandom();
                    bias = 0;
                    if (a->pattern == (unsigned)next) bias = 409;
                    if (roll < (2867 - (bias * 2))) enter(a,20);
                }
            } else {
                enter(a,22);
            }
            break;
        case 2:
            if (grounded(status)) {
                enter(a,!seen ? 6 : 8);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
        case 3:
            if (grounded(status)) {
                enter(a,seen ? 8 : 7);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
    }
}

static void control22(AirControl *c)
{
    AirScreamer *a = c->actor;
    int attackChance;
    int retreatChance;
    int next = 0;
    int bias = 0;
    int status = a->anim.status;
    int distance = c->senses.distance;
    int bearing = c->senses.bearing;
    bool seen = c->senses.detected & 4;
    if (a->side) bias = 409;
    bool landed = airLanded(c);
    int drive = 0;
    switch (a->step) {
        case 0:
            next = 1;
            a->timer = 8192;
            a->hit = true;
            // fall through
        case 1:
            airAhead(c,true,distance / 2, bearing);
            a->step = chance((bias * 2) + 819) ? 2 : 3;
        default:
            break;
        case 2:
            drive = 1;
            if (!landed) {
                if (a->timer) {
                    if (airDistance(&a->pos, &a->target) < 4096) a->step = 1;
                } else {
                    a->step = 0;
                }
            } else {
                a->step = 4;
            }
            break;
        case 3:
            airAhead(c,true,distance / 2, bearing);
            if (landed) {
                a->step = 4;
            } else if (!a->timer) {
                a->step = 0;
            } else if (wrap(bearing - a->rotation.y) >= -113 && wrap(bearing - a->rotation.y) < 113) {
                drive = 2;
            }
            break;
        case 4:
            if (status == ACTIVE(AirHover)) {
                next = 2;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 5;
            }
            break;
        case 5: next = 2; break;
    }
    if (drive == 1) {
        airSteer(c,HoverAdvance,0,0);
    } else {
        airSteer(c,HoverFace,0,0);
    }
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!seen) enter(a,21);
            break;
        case 2:
            if (grounded(status)) {
                enter(a,8);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
        case 1:
            attackChance = airAttackChance(c,distance);
            retreatChance = airRetreatChance(c,distance);
            if (chance(attackChance)) {
                if (a->mode == 3) c->summon = airRandom() <= 2457;
                enter(a,23);
                a->flags |= (1<<4);
            } else if (chance(retreatChance)) {
                enter(a,27);
                a->flags |= (1<<4);
            }
            break;
    }
}

static void control23(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool seen = c->senses.detected & 4;
    int dist1;
    int posDiffAngle;
    int distTest;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    bool landed = airLanded(c);
    airApproach(c,true);
    switch (a->step) {
        case 0:
            distTest = distance + (airRandom() * 4);
            if (airCanGlide(c) && distTest > 32768) {
                a->step = 4;
            } else if (!airCanLand(a) || distTest >= 16384 || (wrap(c->player->yaw - a->rotation.y) < -341 || wrap(c->player->yaw - a->rotation.y) >= 341) || airRandom() >= 819) {
                a->step = 1;
            } else {
                a->step = 2;
            }
            a->timer = 16384;
            break;
        case 1:
            distTest = -1;
            if (a->target.y - a->pos.y > -819 && a->target.y - a->pos.y < 3276) distTest = a->radius + 614;
            dist1 = airDistance(&a->pos, &a->target);
            posDiffAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            if (landed) {
                a->step = 2;
            } else if (dist1 < distTest && (posDiffAngle >= -256 && posDiffAngle < 256)) {
                next = 1;
            } else if (!a->timer) {
                a->step = 0;
            }
            break;
        case 2:
            if (status == ACTIVE(AirHover)) {
                next = 2;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 3;
            }
            break;
        case 3: next = 2; break;
        case 4:
            if (status == ACTIVE(AirHover)) {
                next = 3;
                a->anim.status = BLEND(AirHoverToGlide);
                a->step = 5;
            }
            break;
        case 5: next = 3; break;
    }
    airSteer(c,HoverAdvance,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!airFarFromHome(a)) {
                if (!seen) enter(a,26);
            } else {
                enter(a,27);
            }
            break;
        case 1:
            if (c->player->available) {
                if (status == ACTIVE(AirHover)) enter(a,25);
            } else {
                enter(a,24);
            }
            break;
        case 2:
            if (grounded(status)) {
                airApproach(c,false);
                enter(a,10);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
        case 3:
            if (posture == next) enter(a,38);
            break;
    }
}

static void control24(AirControl *c)
{
    AirScreamer *a = c->actor;
    int next = 0;
    int status = a->anim.status;
    int distance = c->senses.distance;
    bool seen = c->senses.detected & 4;
    bool landed = airLanded(c);
    switch (a->step) {
        case 0:
            a->timer = 8192;
            if (chance(2867)) {
                next = 2;
                airAhead(c,true,32768, a->rotation.y);
                a->step = 4;
            } else {
                a->step = 1;
            }
            break;
        case 1:
            if (landed) a->step = 2;
            break;
        case 4:
            next = 2;
            if (landed) {
                a->step = 2;
            } else if (a->speed > 6144) {
                a->step = 5;
            } else if (airDistance(&a->pos, &a->target) < 12288 || !a->timer) {
                a->step = 1;
            }
            break;
        case 2:
            if (status == ACTIVE(AirHover)) {
                next = 1;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 3;
            }
            break;
        case 3: next = 1; break;
        case 5:
            if (status == ACTIVE(AirHover)) {
                next = 3;
                a->anim.status = BLEND(AirHoverToGlide);
                a->step = 6;
            }
            break;
        case 6: next = 3; break;
    }
    if (next == 2 || next == 3) {
        airSteer(c,HoverAdvance,0,0);
    } else {
        airFollow(c,true);
        airSteer(c,HoverBack,0,0);
    }
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!a->timer || distance > 8192) enter(a,!seen ? 26 : 23);
            break;
        case 1:
            if (grounded(status)) {
                enter(a,!seen ? 13 : 11);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
        case 2:
            break;
        case 3:
            if (airPosture(a) == next) enter(a,39);
            break;
    }
}

static void control26(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int next = false;
    int status = a->anim.status;
    bool landed = airLanded(c);
    switch (a->step) {
        case 0:
            airFollow(c,true);
            // fall through
        case 1:
            a->timer = 16384;
            a->step = 2;
            break;
        case 2:
            if (landed) {
                a->step = 3;
            } else if (airDistance(&a->pos, &a->target) < 2048) {
                airAround(c,true,a->headTarget, 10240);
            } else if (!a->timer) {
                airAround(c,true,a->headTarget, 10240);
                a->step = 1;
            }
            break;
        case 3:
            if (status == ACTIVE(AirHover)) {
                next = true;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 4;
            }
            break;
        case 4:
            next = true;
            break;
    }
    airSteer(c,HoverAdvance,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case false:
            if (airFarFromHome(a)) {
                a->state = 27;
            } else if (!seen) {
                if (!a->timer && !aware && chance(2048)) {
                    a->state = 21;
                } else {
                    break;
                }
            } else {
                a->state = 23;
            }
            a->step = 0;
            break;
        case true:
            if (grounded(status)) {
                enter(a,seen ? 10 : 13);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
    }
}

static void control27(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool seen = c->senses.detected & 4;
    int angleDiff;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    int bearing = c->senses.bearing;
    int targetDistance = airDistance(&a->pos, &a->target);
    bool closer = 0;
    bool landed = airLanded(c);
    switch (a->step) {
        case 0:
            closer = airEvade(c);
            targetDistance = airDistance(&a->pos, &a->target);
            angleDiff = wrap(bearing - a->rotation.y);
            if (airCanGlide(c) && a->speed > 6144 && (outside(angleDiff, 1365) || ((distance < 20480) && outside(angleDiff, 682)))) {
                a->step = 4;
            } else {
                a->timer = 8192;
                a->step = 1;
            }
            break;
        case 1:
            if (landed) {
                a->step = 2;
            } else if (targetDistance < 8192 || (a->flags < 0)) {
                closer = airEvade(c);
            } else if (!a->timer) {
                a->step = 0;
            }
            break;
        case 2:
            if (status == ACTIVE(AirHover)) {
                next = 1;
                a->anim.status = BLEND(AirHoverLoop);
                a->step = 3;
            }
            break;
        case 3: next = 1; break;
        case 4:
            if (status == ACTIVE(AirHover)) {
                next = 2;
                a->anim.status = BLEND(AirHoverToGlide);
                a->step = 5;
            }
            break;
        case 5: next = 2; break;
    }
    airSteer(c,HoverAdvance,0,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (closer || (((seen && distance < 61440) || distance < 16384) && targetDistance < 6144)) {
                enter(a,23);
                a->pattern = 3;
                a->flags |= (1<<4);
            } else if (distance > 122880 && targetDistance < 4096) {
                enter(a,21);
            }
            break;
        case 1:
            if (grounded(status)) {
                enter(a,14);
            } else if (airFloored(a)) {
                a->anim.status = BLEND(AirIdle);
            }
            break;
        case 2:
            if (posture == 3) enter(a,42);
            break;
    }
}

static void control28(AirControl *c)
{
    AirScreamer *a = c->actor;
    airAhead(c,true,2048, a->rotation.y);
    airSteer(c,HoverFace,0,0);
    a->hit = false;
    if (interrupted(c,4096)) return;
    switch (a->mode) {
        case 0: enter(a,18); break;
        case 1:
        case 3: enter(a,19); break;
    }
}

static void control30(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool done = false;
    int status = a->anim.status;
    a->hit = true;
    switch (a->step) {
        case 0:
            if ((status&1)) {
                a->anim.status = BLEND(AirInjuredBite);
                a->step = 1;
            }
            break;
        case 1:
            if (status != BLEND(AirInjuredBite)) {
                a->step = 2;
                a->flags |= (1<<3);
            }
            break;
        case 2:
            if (status != ACTIVE(AirInjuredBite)) done = true;
            break;
    }
    airSteer(c,HoverDrop,0,0);
    switch (takeDamage(c,2457)) {
        case HitNone:
        case HitRecoil:
        case HitRear:
            if (done) enter(a,31);
            break;
        case HitStun:
        case HitKill:
            enter(a,32);
            if (a->health <= 0) {
                a->flags |= (1<<6);
            } else {
                a->flags |= (1<<3);
            }
            break;
    }
}

static void control31(AirControl *c)
{
    AirScreamer *a = c->actor;
    switch (a->step) {
        case 0:
            a->timer = (airRandom() * 2) + 2048;
            airAhead(c,true,16384,
                                      a->rotation.y + mul(airRandom() - 2048, 512));
            a->step = 1;
            break;
        case 1:
            if (!a->timer || airDistance(&a->pos, &a->target) < 8192) a->step = 0;
            break;
    }
    airSteer(c,HoverDive,0,0);
    switch (takeDamage(c,2457)) {
        case HitNone:
            break;
        case HitRecoil:
        case HitRear:
            a->flags |= (1<<3);
            break;
        case HitStun:
        case HitKill:
            enter(a,32);
            if (a->health <= 0) {
                a->flags |= (1<<6);
            } else {
                a->flags |= (1<<3);
            }
            break;
    }
}

static void control33(AirControl *c)
{
    AirScreamer *a = c->actor;
    int targetDistance;
    int targetAngle;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    bool initial = 0;
    int exit = airGlideExit(c);
    switch (a->step) {
        case 64:
            airPlace(c,64);
            a->step = 1;
            break;
        case 0:
            initial = true;
            a->timer = 20480;
            airAhead(c,true,24576, a->rotation.y);
            airAround(c,true,a->target, 20480);
            a->step = 1;
            // fall through
        case 1:
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            if (exit == 2) {
                a->step = 2;
            } else if (exit == 1 || (airCanRise(c) && initial && a->flags < 0 && (targetDistance < 8192 || outside(targetAngle, 682)))) {
                a->step = 4;
            } else if (airCanLand(a) && initial && targetDistance < 16384 && (targetAngle >= -341 && targetAngle <= 341) && chance(2867)) {
                a->step = 2;
            } else if (!a->timer || targetDistance < 12288) {
                a->step = 0;
            }
            break;
        case 2:
            if (status == ACTIVE(AirGlide)) {
                next = 1;
                a->anim.status = BLEND(AirLand);
                a->step = 3;
            }
            break;
        case 3: next = 1; break;
        case 4:
            if (status == ACTIVE(AirGlide)) {
                next = 2;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 5;
            }
            break;
        case 5: next = 2; break;
        case 65:
            airPlace(c,65);
            a->step = 1;
            break;
        case 66:
            airPlace(c,66);
            a->step = 1;
            break;
        case 67:
            airPlace(c,67);
            a->step = 1;
            a->flags |= (1u<<12);
            break;
    }
    airSteer(c,GlideAdvance,0,1);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (c->senses.detected) enter(a,35);
            break;
        case 1:
            if (posture == 1) enter(a,!(c->senses.detected) ? 4 : 6);
            break;
        case 2:
            if (posture == 2) enter(a,!(c->senses.detected) ? 18 : 20);
            break;
    }
}

static void control34(AirControl *c)
{
    AirScreamer *a = c->actor;
    int targetDistance;
    int targetAngle;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    bool initial = false;
    int exit = airGlideExit(c);
    switch (a->step) {
        case 0:
            initial = 1;
            a->timer = 20480;
            airPatrol(c,3);
            a->step = 1;
            // fall through
        case 1:
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            if (exit == 2) {
                a->step = exit;
            } else if (exit == 1 || (airCanRise(c) && initial && a->flags < 0 && (targetDistance < 8192 || outside(targetAngle, 682)))) {
                a->step = 4;
            } else if (airCanLand(a) && initial && targetDistance < 16384 && (targetAngle >= -341 && targetAngle <= 341) && chance(2867)) {
                a->step = 2;
            } else if (!a->timer || targetDistance < 8192) {
                a->step = 0;
            }
            break;
        case 2:
            if (status == ACTIVE(AirGlide)) {
                next = 1;
                a->anim.status = BLEND(AirLand);
                a->step = 3;
            }
            break;
        case 3: next = 1; break;
        case 4:
            if (status == ACTIVE(AirGlide)) {
                next = 2;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 5;
            }
            break;
        case 5: next = 2; break;
    }
    airSteer(c,GlideAdvance,0,1);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if ((c->senses.detected) != 0) enter(a,35);
            break;
        case 1:
            if (posture == next) enter(a,(c->senses.detected) ? 6 : 5);
            break;
        case 2:
            if (posture == next) enter(a,(c->senses.detected) ? 20 : 19);
            break;
    }
}

static void control35(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool heard = c->senses.detected & 1;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int roll;
    int bias;
    int error;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int noise = c->senses.noise;
    int exit = airGlideExit(c);
    bool initial = 0;
    switch (a->step) {
        case 0:
            a->timer = 24576;
            // fall through
        case 1:
            airAround(c,true,a->headTarget, 8192);
            a->step = airCanRise(c) && chance(409) ? 8 : 2;
            break;
        case 2:
            initial = 1;
            // fall through
        case 3:
            if (exit == 2) {
                a->step = 4;
            } else {
                if (exit == 1) {
                    a->step = 8;
                } else if (!a->timer) {
                    if (initial) next = 1;
                    a->step = 0;
                } else if (airDistance(&a->pos, &a->target) < 4096) {
                    a->step = 1;
                } else if (heard || aware || seen) {
                    a->step = 3;
                    if (noise >= 33) {
                        error = wrap(airBearing(&a->pos, &a->headTarget) - a->rotation.y);
                        if (error < 0) error += 3;
                        airAhead(c,true,8192, (error >> 2) + a->rotation.y);
                        a->timer = 24576;
                    }
                }
            }
            break;
        case 4:
            if (status == ACTIVE(AirGlide)) {
                next = 2;
                a->anim.status = BLEND(AirLand);
                a->step = !seen && !aware ? 6 : 7;
            } else if (seen || aware) {
                a->step = 5;
            }
            break;
        case 5:
            if (status == ACTIVE(AirGlide)) {
                next = 3;
                a->anim.status = BLEND(AirLand);
                a->step = 7;
            }
            break;
        case 6:
            if (seen || aware) {
                next = 3;
                a->step = 7;
            } else {
                next = 2;
            }
            break;
        case 7: next = 3; break;
        case 8:
            if (status == ACTIVE(AirGlide)) {
                next = 4;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = !seen && !aware ? 10 : 11;
            } else if (seen || aware) {
                a->step = 9;
            }
            break;
        case 9:
            if (status == ACTIVE(AirGlide)) {
                next = 5;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 11;
            }
            break;
        case 10:
            if (seen || aware) {
                next = 5;
                a->step = 11;
            } else {
                next = 4;
            }
            break;
        case 11: next = 5; break;
    }
    airSteer(c,GlideAdvance,0,2);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
            if (!seen && !aware) {
                if (next == 1) {
                    roll = airRandom();
                    if (a->pattern == (unsigned)next) {
                        bias = 409;
                    } else {
                        bias = 0;
                    }
                    if (roll < (2867 - (bias * 2))) enter(a,43);
                }
            } else {
                enter(a,36);
            }
            break;
        case 2:
            if (posture == 1) enter(a,6);
            break;
        case 3:
            if (posture == 1) enter(a,7);
            break;
        case 4:
            if (posture == 2) enter(a,20);
            break;
        case 5:
            if (posture == 2) enter(a,21);
            break;
    }
}

static void control36(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool heard = c->senses.detected & 1;
    bool aware = c->senses.detected & 2;
    bool seen = c->senses.detected & 4;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int noise = c->senses.noise;
    bool initial = false;
    int exit = airGlideExit(c);
    switch (a->step) {
        case 0:
            a->step = airCanRise(c) && chance(409) ? 8 : 2;
        case 1:
            a->timer = 24576;
            airAround(c,true,a->headTarget, 12288);
            a->step = 2;
            break;
        case 2:
            initial = true;
            // fall through
        case 3:
            if (exit == 2) {
                a->step = 4;
            } else if (exit == 1) {
                a->step = 8;
            } else if (airDistance(&a->pos, &a->target) < 4096) {
                if (initial) next = 1;
                a->step = 0;
            } else if (!a->timer) {
                a->step = 1;
            } else if (seen || heard || aware) {
                a->step = 3;
                if (noise > 32) {
                    int angleDiff = wrap(airBearing(&a->pos, &a->headTarget) - a->rotation.y);
                    airAhead(c,true,12288, (angleDiff / 4) + a->rotation.y);
                    a->timer = 24576;
                }
            }
            break;
        case 4:
            if (status == ACTIVE(AirGlide)) {
                next = 2;
                a->anim.status = BLEND(AirLand);
                a->step = !aware && !heard ? 6 : 7;
            } else if (seen || aware || heard) {
                a->step = 5;
            }
            break;
        case 5:
            if (status == ACTIVE(AirGlide)) {
                next = 3;
                a->anim.status = BLEND(AirLand);
                a->step = 7;
            }
            break;
        case 6:
            next = 3;
            if (seen || aware || heard) {
                a->step = 7;
            } else {
                next = 2;
            }
            break;
        case 7: next = 3; break;
        case 8:
            if (status == ACTIVE(AirGlide)) {
                next = 4;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = !aware && !heard ? 10 : 11;
            } else if (seen || aware || heard) {
                a->step = 9;
            }
            break;
        case 9:
            if (status == ACTIVE(AirGlide)) {
                next = 5;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 11;
            }
            break;
        case 10:
            next = 5;
            if (seen || aware || heard) {
                a->step = 11;
            } else {
                next = 4;
            }
            break;
        case 11: next = 5; break;
    }
    airSteer(c,GlideAdvance,1,1);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
            if (seen) {
                enter(a,37);
            } else if (next == 1) {
                int rand = airRandom();
                int bias = 0;
                if (a->pattern == 1) bias = 409;
                if (rand < (2867 - (bias * 2))) enter(a,35);
            }
            break;
        case 2:
            if (posture == 1) enter(a,seen ? 8 : 6);
            break;
        case 3:
            if (posture == 1) enter(a,seen ? 8 : 7);
            break;
        case 4:
            if (posture == 2) enter(a,seen ? 22 : 20);
            break;
        case 5:
            if (posture == 2) enter(a,seen ? 22 : 21);
            break;
    }
}

static void control37(AirControl *c)
{
    AirScreamer *a = c->actor;
    int retreatChance;
    int attackChance;
    int next = 0;
    int status = a->anim.status;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    int bearing = c->senses.bearing;
    bool seen = c->senses.detected & 4;
    int exit = airGlideExit(c);
    switch (a->step) {
        case 0:
            next = 1;
            a->timer = 8192;
            a->hit = true;
            // fall through
        case 1:
            airAround(c,true,a->headTarget, 16384);
            a->step = 2;
            break;
        case 2:
            if (exit == 2) {
                a->step = 3;
            } else if (exit == 1) {
                a->step = 5;
            } else if (!a->timer) {
                a->step = 0;
            } else if (airDistance(&a->pos, &a->target) < 4096) {
                a->step = 1;
            }
            break;
        case 3:
            if (status == ACTIVE(AirGlide)) {
                next = 2;
                a->anim.status = BLEND(AirLand);
                a->step = 4;
            }
            break;
        case 4: next = 2; break;
        case 5:
            if (status == ACTIVE(AirGlide)) {
                next = 3;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 6;
            }
            break;
        case 6: next = 3; break;
    }
    airSteer(c,GlideAdvance,2,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (!seen) enter(a,36);
            break;
        case 2:
            if (posture == 1) enter(a,8);
            break;
        case 3:
            if (posture == 2) enter(a,22);
            break;
        case 1:
            attackChance = airAttackChance(c,distance);
            retreatChance = airRetreatChance(c,distance);
            if (wrap(bearing - a->rotation.y) >= -256 && wrap(bearing - a->rotation.y) < 256 && distance > 16384 && distance < 32768) attackChance += 819;
            if (chance(attackChance)) {
                if (a->mode == 3) c->summon = airRandom() <= 2457;
                enter(a,38);
                a->flags |= (1<<4);
            } else if (chance(retreatChance)) {
                enter(a,42);
                a->flags |= (1<<4);
            }
            break;
    }
}

static void control38(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool seen = c->senses.detected & 4;
    int range;
    int targetDistance;
    int dy;
    int targetAngle;
    int lostState;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    int exit = airGlideExit(c);
    int interceptTime = airIntercept(c);
    switch (a->step) {
        case 0:
            range = distance + (airRandom() * 4);
            a->step = !airCanRise(c) || range >= 12288 || airRandom() >= 0x333 ? 1 : 4;
            a->timer = 16384;
            break;
        case 1:
            dy = a->target.y - a->pos.y;
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            if (exit == 2) {
                a->step = exit;
            } else if (exit == 1) {
                a->step = 4;
            } else if ((dy >= -0x333 && dy <= 0x333) && (interceptTime > 0x599 && interceptTime < 0x8CD) && (targetAngle >= -0x80 && targetAngle <= 0x80)) {
                next = 1;
            } else {
                if (outside(targetAngle, 0x400) && (targetDistance < 16384)) {
                    next = 2;
                } else if (!a->timer) {
                    a->step = 0;
                }
            }
            break;
        case 2:
            if (status == 35) {
                next = 3;
                a->anim.status = BLEND(AirLand);
                a->step = 3;
            }
            break;
        case 3: next = 3; break;
        case 4:
            if (status == 35) {
                next = 4;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 5;
            }
            break;
        case 5: next = 4; break;
    }
    airSteer(c,GlideAdvance,2,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 2:
            if (!airFarFromHome(a)) {
                lostState = 41;
                if (seen) {
                    if (next == 2) enter(a,39);
                    break;
                }
            } else {
                lostState = 42;
            }
            enter(a,lostState);
            break;
        case 1:
            if (c->player->available && status == 35) enter(a,40);
            break;
        case 3:
            if (posture == 1) {
                airApproach(c,false);
                enter(a,10);
            }
            break;
        case 4:
            if (posture == 2) enter(a,23);
            break;
    }
}

static void control39(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool seen = c->senses.detected & 4;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    int bearing = c->senses.bearing;
    int radius = airDistance(&a->pos, &a->target);
    int angle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
    int exit = airGlideExit(c);
    switch (a->step) {
        case 0:
            airEvade(c);
            airDistance(&a->pos, &a->target);
            if (distance > 24576) {
                radius = 24576;
            } else if (distance > 8192) {
                radius = 49152 - distance;
            } else {
                radius = 40960;
            }
            radius += airRandom() * 2;
            angle = wrap((bearing + 0x800) - a->rotation.y) / 2 + a->rotation.y;
            airAhead(c,true,radius, angle + (airRandom() - 0x800) / 8);
            a->timer = 20480;
            a->step = 1;
            break;
        case 1:
            if (exit == 2) {
                a->step = 2;
            } else if (exit == 1) {
                a->step = 4;
            } else if (radius < 8192 || outside(angle, 0x400) || !a->timer) {
                next = 1;
            }
            break;
        case 2:
            if (status == 35) {
                next = 2;
                a->anim.status = BLEND(AirLand);
                a->step = 3;
            }
            break;
        case 3: next = 2; break;
        case 4:
            if (status == 35) {
                next = 3;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 5;
            }
            break;
        case 5: next = 3; break;
    }
    airSteer(c,GlideAdvance,2,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
            if (seen) {
                if (distance > 28672) {
                    enter(a,38);
                    break;
                }
            }
            if (next == 1) {
                if (a->pattern != 3) a->pattern = 2;
                enter(a,41);
            }
            break;
        case 2:
            if (posture == 1) enter(a,13);
            break;
        case 3:
            if (posture == 2) enter(a,26);
            break;
    }
}

static void control41(AirControl *c)
{
    AirScreamer *a = c->actor;
    bool seen = c->senses.detected & 4;
    int targetDistance;
    int targetAngle;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int exit = airGlideExit(c);
    switch (a->step) {
        case 0:
            airFollow(c,true);
            // fall through
        case 1:
            a->timer = 16384;
            a->step = 2;
            break;
        case 2:
            targetDistance = airDistance(&a->pos, &a->target);
            targetAngle = wrap(airBearing(&a->pos, &a->target) - a->rotation.y);
            if (exit == 2) {
                a->step = 3;
            } else if (exit == 1) {
                a->step = 5;
            } else if (targetDistance < 2048) {
                if (airCanRise(c) && chance(1228)) {
                    a->step = 5;
                } else {
                    next = 1;
                }
            } else if (targetDistance < 16384 && outside(targetAngle, 1024)) {
                next = 2;
            }
            if (!a->timer) {
                airAround(c,true,a->headTarget, 10240);
                a->step = 1;
            }
            break;
        case 3:
            if (status == ACTIVE(AirGlide)) {
                next = 3;
                a->anim.status = BLEND(AirLand);
                a->step = 4;
            }
            break;
        case 4: next = 3; break;
        case 5:
            if (status == ACTIVE(AirGlide)) {
                next = 4;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 6;
            }
            break;
        case 6: next = 4; break;
    }
    airSteer(c,GlideAdvance,1,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
        case 1:
        case 2:
            if (airFarFromHome(a)) {
                a->state = 42;
            } else if (seen) {
                a->state = 38;
            } else if (next == 2) {
                a->state = 39;
            } else if (next == 1) {
                a->state = 36;
            } else {
                break;
            }
            a->step = 0;
            break;
        case 3:
            if (posture == 1) enter(a,!seen ? 13 : 10);
            break;
        case 4:
            if (posture == 2) enter(a,seen ? 23 : 26);
            break;
    }
}

static void control42(AirControl *c)
{
    AirScreamer *a = c->actor;
    int angleDelta;
    int status = a->anim.status;
    int next = 0;
    int posture = airPosture(a);
    int distance = c->senses.distance;
    int bearing = c->senses.bearing;
    bool seen = c->senses.detected & 4;
    int targetDistance = airDistance(&a->pos, &a->target);
    int exit = airGlideExit(c);
    bool closer = 0;
    switch (a->step) {
        case 0:
            closer = airEvade(c);
            targetDistance = airDistance(&a->pos, &a->target);
            angleDelta = wrap(bearing - a->rotation.y);
            if (!airCanRise(c) || (angleDelta < -341 || angleDelta >= 341)) {
                a->timer = 8192;
                a->step = 1;
            } else {
                a->step = 4;
            }
            break;
        case 1:
            if (exit == 2) {
                a->step = 2;
            } else if (exit == 1) {
                a->step = 4;
            } else if (targetDistance < 8192 || (a->flags < 0)) {
                closer = airEvade(c);
            } else if (!a->timer) {
                a->step = 0;
            }
            break;
        case 2:
            if (status == ACTIVE(AirGlide)) {
                next = 1;
                a->anim.status = BLEND(AirLand);
                a->step = 3;
            }
            break;
        case 3: next = 1; break;
        case 4:
            if (status == ACTIVE(AirGlide)) {
                next = 2;
                a->anim.status = BLEND(AirGlideToHover);
                a->step = 5;
            }
            break;
        case 5: next = 2; break;
    }
    airSteer(c,GlideAdvance,2,0);
    if (interrupted(c,4096)) return;
    switch (next) {
        case 0:
            if (closer || (((seen && distance < 61440) || distance < 16384) && targetDistance < 6144)) {
                enter(a,38);
                a->pattern = 3;
                a->flags |= (1<<4);
            } else if (distance > 122880 && targetDistance < 4096) {
                enter(a,36);
            }
            return;
        case 1:
            if (posture == 1) enter(a,14);
            break;
        case 2:
            if (posture == 2) enter(a,27);
            break;
    }
}

static void control43(AirControl *c)
{
    AirScreamer *a = c->actor;
    airAhead(c,true,2048, a->rotation.y);
    airSteer(c,GlideAdvance,1,1);
    a->hit = false;
    if (interrupted(c,4096)) return;
    switch (a->mode) {
        case 0: enter(a,33); break;
        case 1:
        case 3: enter(a,34); break;
    }
}

void airControl(AirControl *c)
{
    AirScreamer *a = c->actor;
    a->timer = a->timer > c->player->dt ? a->timer-c->player->dt : 0;
    c->senses = airPerceive(a,c->tracks,c->player);
    if (a->mode == 3) a->pattern = 0;
    switch (a->state) {
    case 2: control2(c); break;
    case 3: control3(c); break;
    case 4: control4(c); break;
    case 5: control5(c); break;
    case 6: control6(c); break;
    case 7: control7(c); break;
    case 8: control8(c); break;
    case 9: control9(c); break;
    case 10: control10(c); break;
    case 11: control11(c); break;
    case 12: attack(c); break;
    case 13: control13(c); break;
    case 14: control14(c); break;
    case 15: control15(c); break;
    case 16: recoil(c); break;
    case 17: knockdown(c); break;
    case 18: control18(c); break;
    case 19: control19(c); break;
    case 20: control20(c); break;
    case 21: control21(c); break;
    case 22: control22(c); break;
    case 23: control23(c); break;
    case 24: control24(c); break;
    case 25: attack(c); break;
    case 26: control26(c); break;
    case 27: control27(c); break;
    case 28: control28(c); break;
    case 29: recoil(c); break;
    case 30: control30(c); break;
    case 31: control31(c); break;
    case 32: knockdown(c); break;
    case 33: control33(c); break;
    case 34: control34(c); break;
    case 35: control35(c); break;
    case 36: control36(c); break;
    case 37: control37(c); break;
    case 38: control38(c); break;
    case 39: control39(c); break;
    case 40: attack(c); break;
    case 41: control41(c); break;
    case 42: control42(c); break;
    case 43: control43(c); break;
    case 44: recoil(c); break;
    case 45: knockdown(c); break;
    }
}
