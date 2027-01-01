// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_GROANER_CONTROL_H
#define SH1_GROANER_CONTROL_H
#include "groaner_motion.h"

enum {
    DogPatrol = 1, DogChase, DogAttack, DogCircle, DogRecoil,
    DogDownFront, DogDownRight, DogDownLeft, DogDeath
};
enum {
    DogTurning = 1, DogPushed = 2, DogAirborne = 4, DogProne = 8, DogSliding = 16,
    DogAlert = 32, DogBlood = 64, DogDetected = 128, DogStarted = 256, DogJumping = 512,
    DogPursuing = 1024, DogFell = 4096
};

typedef struct {
    GroanerMotion motion;
    CombatPoint pos;
    int state, flags, health, scale, yaw, heading, lastYaw;
    int targetX, targetZ, angle, timer, elapsed, speed, fall, spin;
    int voiceTimer, voice, request, feet;
} Groaner;

typedef struct {
    CombatPoint pos;
    int noise, yaw, dt, gravity;
    unsigned self;
    bool available;
} GroanerTarget;

typedef struct { int base, step; } GroanerSight;
typedef struct { int x, z; bool bite; } GroanerStep;

void groanerInit(Groaner *g, CombatPoint pos, int yaw, int difficulty, bool flag134);
void groanerHurt(Groaner *g, const GroanerTarget *player, int damage, CombatPoint impulse);
GroanerStep groanerControl(Groaner *g, const GroanerTarget *player, const GroanerSight sight[3]);

#endif
