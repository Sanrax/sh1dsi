// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_CREEPER_CONTROL_H
#define SH1_CREEPER_CONTROL_H

#include "actor_collision.h"
#include "actor_motion.h"

enum { BugIdle = 1, BugWalk, BugAttack, BugStun, BugDying };
enum {
    BugRecover = 1, BugBite, BugDeath, BugRollDeath, BugRecoil, BugUnused,
    BugStumble, BugRoll, BugStunned, BugRolling, BugRest, BugWindup, BugScuttle,
    BugDead, BugRolledDead, BugStumbleOnce, BugRollOnce
};
enum {
    BugBit = 1, BugHit = 2, BugAirborne = 4, BugSettled = 8, BugLeader = 16,
    BugReturning = 32, BugCalls = 64, BugReply = 128, BugAlerted = 256
};
enum { BugAttackSound, BugPainSound, BugIdleSound, BugCallSound, BugSoundCount };

typedef struct {
    CombatPoint pos;
    int yaw, heading, speed, fall, health;
    int targetX, targetZ, homeX, homeZ, angle, limit, timer, chirp;
    unsigned flags, state, lastStatus, sounds;
    bool detected;
    ActorMotion anim;
    ActorCollisionKey shape;
} Creeper;

typedef struct {
    CombatPoint player;
    unsigned index;
    int dt, noise;
    bool available;
} CreeperTarget;

typedef struct {
    int x, z;
    bool strike, call, reply;
} CreeperStep;

void creeperInit(Creeper *c, CombatPoint position, int yaw, unsigned step, int difficulty);
void creeperHurt(Creeper *c, CombatPoint player, CombatPoint impulse);
CreeperStep creeperControl(Creeper *c, const CreeperTarget *p, int stunRate, bool answering);
#endif
