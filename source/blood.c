// SPDX-License-Identifier: GPL-3.0-only
// Ground stains from USA env_effects.c, func_800622B8 and func_80062708.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "blood.h"
#include "collision.h"
#include "field_random.h"
#include "vram_layout.h"

typedef struct { int16_t forward, base, side, offset; } Scatter;
static Scatter scatter[34];
static uint8_t start[17], radius[16];
static uint32_t seed;

bool bloodLoad(FILE *file)
{
    char magic[4];
    if (fread(magic,4,1,file) != 1 || memcmp(magic,"SHBL",4) ||
        fread(start,sizeof start,1,file) != 1 || fread(radius,sizeof radius,1,file) != 1 ||
        fread(scatter,sizeof scatter,1,file) != 1 || start[0] || start[16] != 34) return false;
    for (int i = 0; i < 16; i++)
        if (start[i] >= start[i+1] || start[i+1]-start[i] > 3 || radius[i] < 4 ||
            radius[i]+radius[i]/4-1 > 255) return false;
    for (int i = 0; i < 34; i++)
        if (scatter[i].forward <= 0 || scatter[i].side <= 0) return false;
    return loadBloodTexture(file);
}

static int random15(void) { return fieldRandomNext(&seed)>>17; }

void bloodStart(BloodPool *pool, unsigned status, CombatPoint point, int yaw)
{
    if (status >= 16 || pool->count) return;
    int s = sinLerp(yaw*8), c = cosLerp(yaw*8);
    for (int i = start[status+1]; i > start[status]; i--) {
        const Scatter *r = &scatter[i-1];
        int forward = random15()%r->forward+r->base;
        int side = random15()%r->side+r->offset;
        int x = point.x+(forward*s>>12)-(side*c>>12);
        int z = point.z+(forward*c>>12)+(side*s>>12);
        if (abs(collisionFloor(x,z).height-point.y) > 614) continue;
        BloodSpot *spot = &pool->spots[pool->count++];
        spot->point = (CombatPoint){x,point.y,z};
        spot->radius = radius[status]+random15()%(radius[status]>>2);
        spot->tile = random15()%4;
        // field_B bit 2 delays growth until the Q12 timer exceeds 2.5 s.
        // Fold the strict threshold into the negative part of this clock.
        spot->age = random15()%8192-(5*4096/2+1);
        spot->extent = 0;
    }
}

// Stop growing at a ledge. The PS1 randomly chooses axial or diagonal
// probes at half radius, keeping the original height of the corpse.
static bool edge(const BloodSpot *spot, int r)
{
    bool axial = random15()&1;
    for (int i = 0; i < 4; i++) {
        int dx = (i&1) ? r : -r, dz = (i&2) ? r : -r;
        if (axial) {
            if (i < 2) dz = 0;
            else { dz = dx; dx = 0; }
        }
        Floor floor = collisionFloor(spot->point.x+dx,spot->point.z+dz);
        if (floor.type == 0 || floor.type == 7 || floor.type == 12 ||
            abs(floor.height-spot->point.y) > 614) return true;
    }
    return false;
}

void bloodAdvance(BloodPool *pool, int dt, bool rain)
{
    for (unsigned i = 0; i < pool->count; i++) {
        BloodSpot *p = &pool->spots[i];
        int age = p->age;
        if (age < 0) {
            p->age = age+dt > 0 ? 0 : age+dt;
            continue;
        }
        if (rain || age < 5*4096) p->age += dt;
        if (p->age > 45*4096) p->age = 45*4096;
        if (age >= 5*4096) p->extent = p->radius;
        else {
            p->extent = age*p->radius/(5*4096);
            if (edge(p,(p->extent>>1)*16)) {
                p->radius = p->extent;
                p->age = 5*4096;
            }
        }
    }
}
