// SPDX-License-Identifier: GPL-3.0-only
// Adapted from MAP0_S00 Particle_SystemUpdate, Particle_Spawn and
// Particle_MovementUpdate. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include "collision.h"
#include "rain.h"

enum { Radius = 6*4096, Transition = 512 };

static unsigned draw(Rain *r)
{
    r->seed = r->seed*1664525u+1013904223u;
    return r->seed >> 17;
}

// sharedFunc_800D0B18_0_s00(6) changes heavy snow to heavy rain.
// Packed state 0x9a05 selects count curves 40 and 5, respectively.
unsigned rainAdvance(Rain *r, RainView view, RainStep *step)
{
    unsigned remaining = 0;
    if (r->transition < Transition) {
        int angle = 16*++r->transition;
        remaining = 2*(150+((sinLerp(16384+angle)*150)>>12));
        r->count = 2*(150+((sinLerp(24576+angle)*150)>>12));
    }
    r->rippleShift = r->accumulation < 27000 ? 3 : r->accumulation < 135000 ? 4 : 5;
    r->accumulation += r->count;
    if (r->accumulation > 135000) r->accumulation = 135000;
    r->fraction += 33366*4096;
    int dt = r->fraction/1000000;
    r->fraction %= 1000000;
    int mx = r->x-view.x, mz = r->z-view.z;
    bool cut = abs(mx)>10000 || abs(mz)>10000 || mx*mx+mz*mz >= 10001*10001 ||
               abs(r->yaw-view.yaw)>512;
    *step = (RainStep){.dt=dt, .dx=(r->eyeX-view.eyeX)*dt/136, .dz=(r->eyeZ-view.eyeZ)*dt/136,
                       .mx=mx, .mz=mz, .cut=cut, .random=draw(r)};
    r->x = view.x;
    r->z = view.z;
    r->eyeX = view.eyeX;
    r->eyeZ = view.eyeZ;
    r->yaw = view.yaw;
    return remaining;
}

// Particle_PositionRandomize reuses the pass's first draw on both axes.
static void scatter(Rain *r, Raindrop *p, int random)
{
    p->x = random%Radius+(int)draw(r)%Radius-Radius;
    int radius = Radius-abs(p->x);
    p->z = radius ? random%radius+(int)draw(r)%radius-radius : 0;
    p->tailX = p->x;
    p->tailZ = p->z;
}

void rainUpdate(Rain *r, RainStep *step, Raindrop *p)
{
    if (!p->state) {
        if (step->spawned >= 10) return;
        step->spawned++;
        p->y = -Radius + ((int)draw(r)%3)*4096;
        p->tailY = -Radius;
        p->speed = 150;
        scatter(r,p,step->random);
        p->state = 1;
    } else if (p->state == 1) {
        int x = p->x+step->dx, z = p->z+step->dz;
        p->tailY = p->y-p->speed;
        p->speed += 30;
        p->y += p->speed*4*step->dt/136;
        if (abs(x)+abs(z) > Radius && step->cut) {
            scatter(r,p,step->random);
        } else {
            if (abs(x)+abs(z) > Radius) {
                x = -x;
                z = -z;
            }
            p->x = x;
            p->z = z;
            p->tailX = step->cut ? x : x-step->dx;
            p->tailZ = step->cut ? z : z-step->dz;
        }
        if (p->y >= 0) {
            p->y = collisionFloor(r->x+p->x,r->z+p->z).height;
            p->state = 2;
        }
    } else {
        // sharedFunc_800CFFF8_0_s00 keeps splashes fixed in world space.
        int x = p->x+step->mx, z = p->z+step->mz;
        if (++p->state >= 17 || abs(x)+abs(z)>Radius) {
            p->state = 0;
            return;
        }
        p->x = x;
        p->z = z;
    }
}
