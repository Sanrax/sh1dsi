// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 Groaner_AnimUpdate and Groaner_CollisionUpdate.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "groaner_motion.h"

enum { Frames = 397, ShapeCount = 301, BlendPairs = 280 };
typedef struct {
    ActorClip clip;
    uint16_t blendStart, blendCount;
} GroanerClip;
typedef struct { uint16_t first, next; } ShapePair;
struct GroanerTracks {
    GroanerClip clips[DogGroundLeft];
    ActorCollisionKey keys[ShapeCount];
    ShapePair pairs[Frames + BlendPairs];
};

_Static_assert(sizeof(GroanerClip) == 20 && sizeof(ShapePair) == 4, "Groaner motion layout");

static bool valid(const GroanerTracks *tracks)
{
    unsigned start = Frames;
    for (unsigned i = 0; i < DogGroundLeft; i++) {
        const GroanerClip *row = &tracks->clips[i];
        const ActorClip *clip = &row->clip;
        if (clip->reserved || clip->link > DogGroundLeft || clip->first >= clip->last || clip->last >= Frames ||
            clip->rate < 0 || clip->rate > 60*4096 || clip->blendRate <= 0 || clip->blendRate > 32*4096 ||
            !row->blendCount || row->blendStart != start) return false;
        start += row->blendCount;
    }
    if (start != Frames + BlendPairs) return false;
    for (unsigned i = 0; i < start; i++) {
        ShapePair p = tracks->pairs[i];
        if (i >= Frames && p.first == UINT16_MAX && p.next == UINT16_MAX) continue;
        if (p.first >= ShapeCount || p.next >= ShapeCount) return false;
    }
    for (unsigned i = 0; i < ShapeCount; i++) {
        const ActorCollisionKey *k = &tracks->keys[i];
        if (k->topY > k->hitBottomY || k->topY > k->bodyBottomY || k->bodyRadius < 0 ||
            k->bodyRadius > 4096 || k->hitRadius < 0 || k->hitRadius > 4096) return false;
    }
    return true;
}

GroanerTracks *groanerTracksRead(FILE *file, unsigned count)
{
    if (count != ShapeCount) return NULL;
    GroanerTracks *tracks = malloc(sizeof *tracks);
    if (tracks && (fread(tracks, sizeof *tracks, 1, file) != 1 || !valid(tracks))) {
        free(tracks);
        return NULL;
    }
    return tracks;
}

static void collision(const GroanerTracks *tracks, GroanerMotion *m)
{
    unsigned id = m->anim.status/2;
    const GroanerClip *row = &tracks->clips[id-1];
    unsigned key = m->anim.key;
    unsigned alpha = m->anim.time & 4095;
    if (m->anim.status & 1) {
        if (id == DogIdle) m->relative = key-row->clip.first;
        if (id == DogRecoilFront) m->relative = 5;
        if (id == DogRecoilRight) m->relative = 13;
        if (id == DogRecoilLeft) m->relative = 25;
    } else {
        unsigned index = row->blendCount == 1 ? 0 : (unsigned)m->relative;
        if (index >= row->blendCount) return;
        key = row->blendStart+index;
        alpha = m->anim.alpha;
    }
    ShapePair p = tracks->pairs[key];
    if (p.first != UINT16_MAX)
        m->shape = actorCollisionBlend(&tracks->keys[p.first], &tracks->keys[p.next], alpha);
}

void groanerAnimate(const GroanerTracks *tracks, GroanerMotion *m, int speed, int speedLimit,
                    int turn, bool alert, int dt)
{
    unsigned id = m->anim.status/2;
    const ActorClip *clip = &tracks->clips[id-1].clip;
    int rate = clip->rate;
    switch (id) {
    case DogLeap: rate = m->anim.time < 226*4096 ? 24*4096 : 30*4096; break;
    case DogFallForward: rate = alert ? 32*4096 : 103*1024; break;
    case DogFallRight:
    case DogFallLeft: rate = alert ? 30*4096 : 90*1024; break;
    case DogRun:
        if (turn && speed < 4096) speed = 4096;
        // Original Q12_DIV shifts in 32 bits. A hard clockwise turn
        // can exceed 26,214, so wrap explicitly before signed division.
        rate = (int32_t)((uint32_t)speed*20u*4096u)/speedLimit;
        break;
    }
    actorMotionStep(&m->anim, clip, rate, dt);
    id = m->anim.status/2;
    int step = (dt*(id == DogWalk ? 1024 : 1536))>>12;
    int target = id == DogWalk ? 384 : (id == DogRun || id == DogWindup || id == DogLeap) ? 640 : 0;
    if (turn < 0) target = -target;
    if (!turn) target = 0;
    if (target-m->flex > step) m->flex += step;
    else if (m->flex-target > step) m->flex -= step;
    else m->flex = target;
    collision(tracks, m);
}

static ActorRotation bend(unsigned bone, int angle)
{
    int c = cosLerp(angle*8), s = sinLerp(angle*8);
    return (ActorRotation){bone, {{c,0,-s},{0,4096,0},{s,0,c}}};
}

void groanerFlex(int angle, ActorRotation extra[4])
{
    // DOG.ANM has hips at 1, head at 3 and jaw at 4.
    extra[0] = bend(1, angle);
    extra[1] = bend(3, angle>>2);
    extra[2] = extra[1];
    extra[2].bone = 4;
    extra[3].bone = 0;
}
