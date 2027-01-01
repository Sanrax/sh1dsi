// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_GROANER_MOTION_H
#define SH1_GROANER_MOTION_H
#include <stdio.h>
#include "actor_collision.h"
#include "actor_motion.h"
#include "actor.h"

enum {
    DogJumpDeath = 1, DogRecoilFront, DogFallForward, DogStunFront,
    DogRightDeath, DogRecoilRight, DogFallRight, DogStunRight, DogIdle, DogLeap,
    DogLeftDeath, DogRecoilLeft, DogFallLeft, DogStunLeft, DogWindup, DogRun, DogWalk,
    DogDeadFront, DogDeadRight, DogDeadLeft, DogGroundFront, DogGroundRight, DogGroundLeft
};

typedef struct {
    ActorMotion anim;
    ActorCollisionKey shape;
    int relative, flex;
} GroanerMotion;

typedef struct GroanerTracks GroanerTracks;
GroanerTracks *groanerTracksRead(FILE *file, unsigned count);
void groanerAnimate(const GroanerTracks *tracks, GroanerMotion *motion, int speed, int speedLimit,
                    int turn, bool alert, int dt);
void groanerFlex(int angle, ActorRotation extra[4]);
#endif
