// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_ACTOR_MOTION_H
#define SH1_ACTOR_MOTION_H
#include <stdint.h>

// A pair of Anim_BlendLinear and Anim_PlayOnce/Loop states. Clip IDs
// start at one. A zero link repeats the inclusive range.
typedef struct {
    int32_t blendRate, rate;
    uint16_t first, last, link, reserved;
} ActorClip;

typedef struct {
    int time, alpha; // Q12 animation clock and crossfade.
    unsigned status, key, drawFrame, drawNext;
} ActorMotion;

void actorMotionStart(ActorMotion *motion, unsigned clip, unsigned frame);
void actorMotionStep(ActorMotion *motion, const ActorClip *clip, int rate, int dt);
#endif
