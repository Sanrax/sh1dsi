// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 AirScreamer_Init, Control_0 and shared detection helpers.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "air_behavior.h"
#include "enemy_internal.h"
#include "field_random.h"
#include "fixed_angle.h"

static int mul(int x, int y) { return (int)(((int64_t)x*y)>>12); }

int airRandom(void)
{
    unsigned r = fieldRandomNext(&enemyRandomState)>>17; // Rng_RandQ12
    return ((2*r ^ r)>>3)&4095;
}

static int squared(int x, int z)
{
    return mul(x,x) + mul(z,z);
}

int airDistance(const CombatPoint *from, const CombatPoint *to)
{
    unsigned d = squared(to->x-from->x,to->z-from->z);
    return sqrt64((uint64_t)d<<12);
}

int airBearing(const CombatPoint *from, const CombatPoint *to)
{
    // func_80080478. The controls use the low (yaw) half of its result.
    return fixedAngle(to->x-from->x,to->z-from->z);
}

void airInit(AirScreamer *a, const AirTracks *tracks, CombatPoint home, int yaw,
             unsigned slot, unsigned step, int difficulty, Floor floor)
{
    *a = (AirScreamer){.pos=home,.home=home,.rotation.y=yaw,.heading=yaw,
                       .slot=slot,.spawnStep=step,.side=!(slot&1),.pattern=slot%3,
                       .health=380*4096+100*airRandom()};
    if (difficulty) a->health += difficulty*100*airRandom();
    if (floor.type != 0 && floor.type != 7 && floor.type != 12) a->floorHeight = floor.height;
    unsigned clip = AirIdle;
    a->state = 3;
    a->mode = 1;
    switch (step) {
    case 0: case 2:
        a->state = 5;
        clip = AirWalk;
        break;
    case 3: case 9:
        a->state = 19;
        clip = AirHover;
        if (step == 9) {
            a->mode = 3;
            a->pattern = 2;
            a->health *= 4;
        }
        break;
    case 4: case 5:
        a->mode = 0;
        a->state = step == 4 ? 4 : 18;
        clip = step == 4 ? AirWalk : AirHover;
        a->step = 64;
        break;
    case 6: case 7: case 10: case 11:
        a->mode = 0;
        a->state = 33;
        a->pattern = 2;
        a->step = step == 6 ? 64 : step == 11 ? 65 : step == 7 ? 66 : 67;
        clip = AirGlide;
        if (step == 10) a->health -= a->health/4;
        break;
    case 8:
        a->state = 9;
        a->pattern = 4;
        clip = AirBiteEnd;
        break;
    }
    actorMotionStart(&a->anim,clip,tracks->clips[clip-1].first);
    airFrameFlags(a,tracks,floor);
    airFrameFlags(a,tracks,floor);
    a->pos.y = floor.height;
}

// sharedFunc_800D3DFC. Some spawns can return on a later room entry.
bool airKeepDefeat(const AirScreamer *a)
{
    if (a->slot >= 32) return false;
    int chance;
    switch (a->spawnStep) {
    case 1: case 8: case 9: chance = 0; break;
    case 10: chance = 4096; break;
    case 2: case 3: chance = 1228; break;
    default: chance = 2867; break;
    }
    return airRandom() >= chance;
}

// sharedFunc_800D2390. The low eleven bits are pending sound requests.
// Preserve edges from the previous frame before replacing the posture flags.
void airFrameFlags(AirScreamer *a, const AirTracks *tracks, Floor floor)
{
    unsigned old = a->flags, key = tracks->flags[a->anim.key];
    bool grounded = floor.type != 7 && a->pos.y >= floor.height-614;
    bool valid = floor.type != 0 && floor.type != 12;
    bool falling = !(key&3);
    bool glide = (key&66) == 66, hover = (key&66) == 2;
    bool land = falling && (key&4);
    bool edge = (key&128) && !(old&(1<<27));
    unsigned flags = old & (0xe0000000u | (1<<16) | (3<<11));
    if ((old&(1<<14)) && !(old&(1<<15))) flags |= 1<<3;
    if (edge && hover) flags |= 1<<7;
    if (edge && glide) flags |= 1<<8;
    if (falling && valid && floor.type != 7 && a->pos.y < floor.height-409 &&
        !(old & (land ? 1<<22 : 1<<21))) flags |= 1<<9;
    if ((key&1) && grounded) {
        flags |= 1<<13;
        if (valid && !(old&(1<<13))) flags |= 1<<10;
    }
    flags |= (old&(1<<14))<<1;
    if (key&1) flags |= 1<<17;
    if (!(key&2)) flags |= 1<<18;
    if (hover) flags |= 1<<19;
    if (glide) flags |= 1<<20;
    if (falling) flags |= (land ? 1<<22 : 1<<21) | (key&8 ? 1<<24 : 1<<23);
    flags |= (key&0x30)<<21;
    flags |= (key&128)<<20;
    if (old & ((1<<6)|(1<<28))) flags |= 1<<28;
    a->flags = (int32_t)flags;
}

// sharedFunc_800D4A80. The order matters when posture bits overlap.
int airPosture(const AirScreamer *a)
{
    if (a->health < 0) return 0;
    if (a->flags & (1<<17)) return 4;
    if (a->flags & (1<<18)) return 1;
    return a->flags & (1<<19) ? 2 : 3;
}

// sharedFunc_800D3814. Exposure rises while Harry aims at this actor.
int airThreat(const AirScreamer *a, const AirTarget *p)
{
    int angle = abs(enemyAngleDelta(airBearing(&p->pos,&a->pos),p->yaw));
    int proximity = ((8*4096-airDistance(&p->pos,&a->pos))>>3) - angle;
    int dist = proximity > 0 ? proximity*4 : 0;
    if (!p->aiming) return dist+2048;
    return dist + (p->aimTime > 8192 ? 8192 : p->aimTime) + (p->targeted ? 4096 : 0);
}

// sharedFunc_800D2FB4 and 800D31D0. Noise scales the radius while
// aiming scales its square. Both tests can alert through an obstruction.
static bool near(const AirScreamer *a, const AirTracks *tracks, const AirTarget *p,
                 int sense, int strength)
{
    unsigned clip = a->anim.status/2;
    unsigned i = sense ? tracks->choices[a->side][a->pattern] :
                 (a->flags & (3<<19)) ? 2 : !(clip == AirBiteStart || clip == AirBiteEnd);
    int range = tracks->offsets[sense][i][0] + 2048*(p->difficulty+1);
    int offset = tracks->offsets[sense][i][1];
    int x = p->pos.x-a->pos.x-mul(offset,sinLerp(a->rotation.y*8));
    int z = p->pos.z-a->pos.z-mul(offset,cosLerp(a->rotation.y*8));
    if (sense && (a->state == 3 || a->state == 9)) range += 4096;
    if (!sense) range = mul(range,strength);
    int limit = mul(range,range);
    return squared(x,z) <= (sense ? mul(limit,strength) : limit);
}

// sharedFunc_800D3758. Distance and yaw refer to the last sighting.
// The next head target prefers sight, then noise, then proximity.
AirPerception airPerceive(AirScreamer *a, const AirTracks *tracks, const AirTarget *p)
{
    AirPerception result = {.noise=p->noise*256};
    unsigned i = p->flashlight ? (p->dark ? 2 : 3) : airPosture(a) == 3;
    int angle = enemyAngleDelta(airBearing(&a->pos,&p->pos),a->rotation.y+a->bend);
    int threat = airThreat(a,p);
    if (abs(angle) <= tracks->ranges[i][1] && airDistance(&a->pos,&p->pos) <= tracks->ranges[i][0]) {
        CombatPoint from = a->pos, to = p->pos;
        from.y += a->top;
        to.y += p->top;
        if (!collisionBlocksLine(from,to)) {
            a->headTarget = to;
            result.detected |= 4;
        }
    }
    result.distance = airDistance(&a->pos,&a->headTarget);
    result.bearing = airBearing(&a->pos,&a->headTarget);
    if (near(a,tracks,p,1,threat)) result.detected |= 2;
    if (near(a,tracks,p,0,result.noise)) result.detected |= 1;
    if (result.detected && !(result.detected&4)) {
        int distance = result.detected&1 ? result.noise : threat < 6144 ? 6144 : threat;
        int heading = airBearing(&a->pos,&p->pos);
        a->headTarget = (CombatPoint){a->pos.x+mul(distance,sinLerp(heading*8)),p->pos.y+p->offset,
                                      a->pos.z+mul(distance,cosLerp(heading*8))};
    }
    return result;
}
