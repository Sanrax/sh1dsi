// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 MAP0_S00 particle.c. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include "fixed_angle.h"
#include "swarm.h"

// Keep the original Rng_Rand16 range and draw order on a local stream.
static int draw(Swarm *s)
{
    s->seed = s->seed*1664525u + 1013904223u;
    return s->seed >> 17;
}

// func_800D0394 initializes ground groups first, then the airborne group.
void swarmStart(Swarm *s)
{
    s->seed = 0;
    for (int i = 0; i < InsectCount; i++) {
        bool ground = i < GroundCount;
        CameraVector p = s->centers[ground ? 1+i/InsectsPerGroup : 0];
        if (ground) {
            p.x += draw(s)%4096-2048;
            p.z += draw(s)%4096-2048;
        } else {
            p.x += draw(s)%20480-10240;
            p.y += -draw(s)%16384;
            p.z += draw(s)%20480-10240;
        }
        s->insects[i] = (Insect){.position = p, .mode = 1};
    }
}

// func_800D0600 gates both populations on the first two origins.
bool swarmNear(const Swarm *s, int x, int z)
{
    for (int i = 0; i < 2; i++)
        if (abs(x-s->centers[i].x)+abs(z-s->centers[i].z) < 40*4096) return true;
    return false;
}

static void change(Insect *p, int mode)
{
    p->mode = mode;
    p->age = 0;
}

static void scatter(Swarm *s, Insect *p)
{
    p->dx += draw(s)%9-4;
    p->dz += draw(s)%9-4;
}

static void heading(Insect *p, int angle, int shift)
{
    p->dx = sinLerp(angle*8)*3 >> shift;
    p->dz = cosLerp(angle*8)*3 >> shift;
}

static int clampSpeed(int speed, int low, int high)
{
    return speed < low ? low : speed > high ? high : speed;
}

// func_800D012C tests proximity before func_800CE544 moves the insect.
static void crawl(Swarm *s, Insect *p, int i, int dt, int x, int z)
{
    int dx = (x-p->position.x)>>4, dz = (z-p->position.z)>>4;
    bool near = abs(dx)<256 && abs(dz)<256 && dx*dx+dz*dz < 256*256;
    p->position.x += p->dx*dt/136;
    p->position.z += p->dz*dt/136;
    switch (p->mode) {
        case 1:
            p->age++;
            if (near) {
                if (draw(s)%2) change(p,5);
                else p->mode = 6;
            }
            if (p->age > 100+draw(s)%128) change(p,1+3*(draw(s)%2));
            scatter(s,p);
            break;
        case 2:
            p->age++;
            if (near) change(p,5);
            scatter(s,p);
            if (p->age > 100+draw(s)%128) {
                change(p,3+draw(s)%2);
                heading(p,draw(s)%4096,8);
            }
            break;
        case 3:
            if (++p->age > 100+draw(s)%128) {
                change(p,2);
                p->dx = p->dz = 0;
            }
            if (near) change(p,5);
            break;
        case 4: {
            CameraVector home = s->centers[1+i/InsectsPerGroup];
            p->age++;
            heading(p,fixedAngle(home.x-p->position.x, home.z-p->position.z),8);
            if (near) change(p,5+draw(s)%2);
            if (p->age > 192) {
                change(p,1+draw(s)%2);
                p->dx = p->dz = 0;
            }
            break;
        }
        case 5:
            if (!p->age) heading(p,fixedAngle((p->position.x-x)>>4,(p->position.z-z)>>4),4);
            if (near) p->age = 0;
            if (p->age > 16) change(p,2);
            p->age++;
            break;
        case 6:
            if (++p->age > 20+draw(s)%2) {
                if (near) change(p,5+draw(s)%2);
                else p->mode = 1+3*(draw(s)%2);
            }
            scatter(s,p);
            break;
    }
    int limit = p->mode == 5 ? 64 : 20;
    p->dx = clampSpeed(p->dx,-limit,limit);
    p->dz = clampSpeed(p->dz,-limit,limit);
}

// func_800CD1F4. Rotation is Q12 turns, velocity is Q12 per 30 Hz update.
static void fly(Swarm *s, Insect *p, int i, int dt, const CameraVector *hand)
{
    bool redirect = draw(s)%65 == 64;
    p->position.x += p->dx*dt/136;
    p->position.y += p->dy*dt/136;
    p->position.z += p->dz*dt/136;
    p->dx = clampSpeed(p->dx,-256,255);
    p->dy = clampSpeed(p->dy,-255,255);
    p->dz = clampSpeed(p->dz,-255,255);
    if (p->mode == 5) {
        int x, y, z;
        if (i < 10+draw(s)%10 || !hand) {
            x = (s->centers[0].x-p->position.x)>>4;
            y = (s->centers[0].y-p->position.y)>>4;
            z = (s->centers[0].z-p->position.z)>>4;
        } else {
            x = hand->x-(p->position.x>>4);
            y = hand->y-(p->position.y>>4);
            z = hand->z-(p->position.z>>4);
        }
        int yaw = fixedAngle(x,z), pitch = fixedAngle(y,sqrt32(x*x+z*z));
        p->dx += sinLerp(yaw*8)*80 >> 12;
        p->dz += cosLerp(yaw*8)*80 >> 12;
        p->dy += sinLerp(pitch*8)*40 >> 12;
        if (p->age > 80+draw(s)%64 || (redirect && p->age > 80)) change(p,1+draw(s)%3);
        else p->age++;
        return;
    }
    p->dy = clampSpeed(p->dy+draw(s)%9-4,-16,16);
    int duration;
    if (p->mode == 3) {
        // Both axes deliberately use the same sine in the original.
        if (!p->age) p->dx = p->dz = sinLerp((draw(s)%4096)*8)*5 >> 7;
        duration = 100+draw(s)%128;
    } else {
        int angle = (p->age+i)*32;
        p->dx += sinLerp(angle*8)*40 >> 12;
        p->dz += cosLerp(angle*8*p->mode)*40 >> 12;
        duration = 128+draw(s)%(p->mode == 1 ? 32 : 64);
    }
    if (p->age > duration) change(p,1+draw(s)%3);
    else p->age++;
    if (redirect) change(p,5);
}

void swarmStep(Swarm *s, int dt, int x, int z, const CameraVector *handQ8)
{
    for (int i = 0; i < GroundCount; i++) crawl(s,&s->insects[i],i,dt,x,z);
    for (int i = 0; i < InsectsPerGroup; i++) fly(s,&s->insects[GroundCount+i],i,dt,handQ8);
}
