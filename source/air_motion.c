// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 sharedFunc_800D76A0, 800D7714 and 800D77D0 (MAP0_S01 symbol names).
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "air_motion.h"

_Static_assert(sizeof(AirTracks) == 1548, "Air Screamer track layout");

bool airTracksRead(FILE *file, AirTracks *tracks)
{
    if (fread(tracks,sizeof *tracks,1,file) != 1 || tracks->reserved) return false;
    for (unsigned i = 0; i < 27; i++) {
        const ActorClip *c = &tracks->clips[i];
        if (c->first >= c->last || c->last >= 524 || c->link > 27 || c->reserved ||
            !c->rate || c->rate < -2 || c->rate > 60*4096 ||
            !c->blendRate || c->blendRate < -1 || c->blendRate > 60*4096) return false;
    }
    for (unsigned i = 0; i < 16; i++) if (tracks->points[i].bone >= 17) return false;
    for (unsigned i = 0; i < 2; i++)
        for (unsigned j = 0; j < 6; j++) if (tracks->choices[i][j] > 2) return false;
    for (unsigned i = 0; i < 3; i++)
        for (unsigned j = 0; j < 4; j++)
            for (unsigned k = 0; k < 4; k++)
                if (tracks->glide[i][j][k] < 8 || tracks->glide[i][j][k] > 10) return false;
    return true;
}

static int transitionRate(unsigned status, bool control1)
{
    switch (status) {
    case 2*AirIdle+1: return control1 ? 15 : 30;
    case 2*AirHover: return control1 ? 30 : 24;
    case 2*AirGlide: return control1 ? 60 : 40;
    case 2*AirLaunch:
    case 2*AirGlideToHover: return control1 ? 30 : 72;
    case 2*AirLaunch+1: return control1 ? 30 : 40;
    case 2*AirGlideToHover+1: return control1 ? 20 : 18;
    default: return 10;
    }
}

static int walkRate(int speed, int turn)
{
    int forward = speed*40, spin = turn*180; // Q12(0.01), Q12(0.044)
    int rate = abs(spin) < abs(forward) ? forward : spin;
    return rate && abs(rate) < 20*4096 ? 20*4096 : rate;
}

static int flightRate(const ActorMotion *motion, bool control1, int speed, int turn,
                      int fall, int height, int health)
{
    unsigned id = motion->status/2;
    switch (id) {
    case AirStun: return motion->key == 96 && health <= 0 ? 0 : 5*4096;
    case AirWalk: return walkRate(speed,turn);
    case AirHover: return control1 ? 20*4096 - 2*fall : 24*4096;
    case AirGlide:
        return control1 ? 20*4096 + (abs(speed-4*4096)*3>>1) + (-fall*3>>1) : 40*4096;
    case AirHoverFall:
    case AirGlideFall:
    case AirLand: {
        if (height <= 0) return 20*4096;
        int impact = id == AirLand ? 333 : id == AirHoverFall ? 189 : 215;
        int remaining = (impact*4096-motion->time)*4096/height;
        int rate = (int)(((int64_t)fall*remaining)>>12);
        return rate < 1228 ? 1228 : rate > 30*4096 ? 30*4096 : rate;
    }
    default: return 10*4096;
    }
}

void airAnimate(const AirTracks *tracks, ActorMotion *motion, bool control1, int speed,
                int turn, int fall, int height, int health, int dt)
{
    // Check movement before reading the clip. A change begins blending this tick.
    unsigned status = motion->status;
    if (status == 2*AirIdle+1 || status == 2*AirBiteStart+1 || status == 2*AirBiteEnd+1) {
        if (speed || turn) motion->status = 2*AirWalk;
    } else if (status == 2*AirWalk+1 && !speed && !turn) motion->status = 2*AirIdle;

    unsigned id = motion->status/2;
    if (!id || id > 27) return;
    ActorClip clip = tracks->clips[id-1];
    if (clip.blendRate < 0) clip.blendRate = transitionRate(motion->status,control1)*4096;
    int rate = clip.rate;
    if ((motion->status & 1) && rate < 0)
        rate = rate == -1 ? transitionRate(motion->status,control1)*4096 :
               flightRate(motion,control1,speed,turn,fall,height,health);
    actorMotionStep(motion,&clip,rate,dt);
}
