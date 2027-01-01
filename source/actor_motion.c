// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 Anim_BlendLinear, Anim_PlayOnce and Anim_PlayLoop.
// Copyright (C) 2026 shdecompilations
#include "actor_motion.h"

void actorMotionStart(ActorMotion *motion, unsigned clip, unsigned frame)
{
    *motion = (ActorMotion){.status = 2*clip+1, .time = frame*4096, .key = frame,
                            .drawFrame = frame*4096, .drawNext = frame};
}

void actorMotionStep(ActorMotion *motion, const ActorClip *clip, int rate, int dt)
{
    if (!(motion->status & 1)) {
        int alpha = motion->alpha + (int)(((int64_t)dt*clip->blendRate)>>12);
        unsigned from = motion->key;
        motion->time = (alpha >= 2048 ? clip->first : from)*4096;
        if (alpha >= 4096) {
            from = motion->key = clip->first;
            alpha = 0;
            motion->status++;
        }
        motion->alpha = alpha;
        motion->drawFrame = from*4096+alpha;
        motion->drawNext = clip->first;
        return;
    }

    int step = (int)(((int64_t)dt*rate)>>12);
    int time = motion->time + step;
    int start = clip->first*4096, end = clip->last*4096;
    if (!clip->link) {
        int duration = end+4096-start;
        while (time < start) time += duration;
        while (time >= end+4096) time -= duration;
    } else if (step && (time >= end || time <= start)) {
        time = time >= end ? end : start;
        motion->status = 2*clip->link;
    }
    motion->time = time;
    motion->key = time>>12;
    motion->alpha = 0;
    motion->drawFrame = time;
    motion->drawNext = motion->key == clip->last ? (clip->link ? clip->last : clip->first) : motion->key+1;
}
