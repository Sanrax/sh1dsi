// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 sharedFunc_800D62D8 through 800D7440 and 800D8714.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "air_flight.h"
#include "fixed_angle.h"

static int mul(int x, int y) { return (int)(((int64_t)x*y)>>12); }
static int root(int n) { return sqrt64((uint64_t)n<<12); }

static int magnitude(CombatPoint v)
{
    return root(mul(v.x,v.x)+mul(v.y,v.y)+mul(v.z,v.z));
}

// sharedFunc_800D7120 / 800D71F0. Brake against the remaining displacement
// before approaching the requested speed, including for angular velocities.
static int accelerate(int speed, AirAxis axis, int dt)
{
    int accel = abs(axis.acceleration), target = axis.target;
    if (!accel) return speed;
    if (axis.brake && target) {
        int stopping = (int32_t)((uint32_t)mul(target,target)<<12)/(2*accel);
        int distance = abs(axis.remaining);
        if (distance < stopping) {
            int limit = root(mul(distance,2*accel));
            if (!limit) limit = 1;
            if (target > limit) target = limit;
            if (target < -limit) target = -limit;
        }
    }
    if (speed < target) {
        speed += mul(dt,accel);
        if (speed > target) speed = target;
    } else if (speed > target) {
        speed += mul(dt,-accel);
        if (speed < target) speed = target;
    }
    return speed;
}

static AirAxis tilt(int value, int rotation)
{
    if (value > 512) value = 512;
    if (value < -512) value = -512;
    int angle = value-rotation;
    angle = angle > 5 ? angle-5 : angle < -5 ? angle+5 : 0;
    return (AirAxis){1,5461,angle > 0 ? 1365 : angle < 0 ? -1365 : 0,angle};
}

static void rotate(int16_t *rotation, int16_t *speed, AirAxis axis, int dt)
{
    int rate = accelerate(*speed,axis,dt);
    *speed = rate;
    *rotation += mul(dt,rate);
}

static void steer(AirScreamer *a, AirFlight *flight, int dt)
{
    AirAxis *axes = flight->axis;
    flight->flags &= ~0x2b;
    a->speed = accelerate(a->speed,axes[0],dt);
    a->fall = accelerate(a->fall,axes[1],dt);
    axes[0].brake = axes[1].brake = 0;
    rotate(&a->rotation.y,&a->rotationSpeed.y,axes[3],dt);
    bool glide = airPosture(a) == 3;
    axes[2] = tilt(glide ? mul(a->fall,-81) : 0,a->rotation.x);
    axes[4] = tilt(glide ? mul(a->rotationSpeed.y,614) : 0,a->rotation.z);
    rotate(&a->rotation.x,&a->rotationSpeed.x,axes[2],dt);
    rotate(&a->rotation.z,&a->rotationSpeed.z,axes[4],dt);
    AirAxis neck = axes[5];
    neck.brake = 1;
    rotate(&a->bend,&a->bendSpeed,neck,dt);
    a->heading = a->rotation.y;
}

static CombatPoint wallOffset(const AirScreamer *a, const AirTracks *tracks, CombatPoint step)
{
    int posture = airPosture(a);
    int radius = tracks->moving[posture][1];
    int bottom = a->pos.y + tracks->moving[posture][0];
    int x = a->pos.x, z = a->pos.z;
    if (a->speed) {
        int heading = a->speed < 0 ? a->heading^2048 : a->heading;
        int reach = radius > 1638 ? radius-1638 : 0;
        x += mul(reach,sinLerp(heading*8));
        z += mul(reach,cosLerp(heading*8));
        radius = 1638;
    }
    int oldX = x, oldZ = z;
    collisionMoveFlying(&x,&z,step.x,step.z,bottom,radius);
    step.x = x-oldX;
    step.z = z-oldZ;
    int floor = collisionFloor(a->pos.x+step.x,a->pos.z+step.z).height;
    if (posture == 4 ? floor < a->pos.y : step.y > 0 && floor < a->pos.y-2048)
        step.x = step.z = 0;
    return step;
}

// sharedFunc_800D6A60. Velocity after wall and floor contact is used both
// for the stopped glide test and the next vertical motion step.
static CombatPoint move(AirScreamer *a, const AirTracks *tracks, CombatPoint velocity, int dt)
{
    CombatPoint step = {mul(dt,velocity.x),mul(dt,velocity.y),mul(dt,velocity.z)};
    CombatPoint offset = wallOffset(a,tracks,step);
    bool blocked = (offset.x>>4) != (step.x>>4) || (offset.z>>4) != (step.z>>4);
    a->pos.x += offset.x;
    a->pos.z += offset.z;
    a->flags &= ~(3u<<30);
    if (blocked) {
        a->flags |= 1u<<31;
        int inverse = 16777216/dt;
        velocity.x = mul(offset.x,inverse);
        velocity.z = mul(offset.z,inverse);
    }
    int floor = collisionFloor(a->pos.x,a->pos.z).height;
    if (a->pos.y >= floor && offset.y >= 0) {
        a->pos.y = floor;
        velocity.y = 0;
    } else {
        a->pos.y += offset.y;
        if (a->pos.y >= floor) {
            a->flags |= 1<<30;
            blocked = true;
            a->pos.y = floor;
            velocity.y = 0;
        }
    }
    if (blocked) {
        // sharedFunc_800D6C7C tests the attempted displacement.
        int length = magnitude(step);
        if (length > 5*4096) a->damage += length-5*4096;
        if (length > 6*4096) {
            int scale = (length-6*4096)*4096/length;
            a->impulse.x += mul(mul(step.x,scale),3276);
            a->impulse.y += mul(mul(step.y,scale),3276);
            a->impulse.z += mul(mul(step.z,scale),3276);
        }
    }
    return velocity;
}

// sharedFunc_800D6600 applies weapon shock as a second displacement.
static void recoil(AirScreamer *a, const AirTracks *tracks, int dt)
{
    if (!a->recoil && !(a->impulse.x | a->impulse.y | a->impulse.z)) {
        a->recoilPitch = 0;
        a->recoilYaw = a->rotation.y;
        return;
    }
    CombatPoint impulse = {3*a->impulse.x,3*a->impulse.y,3*a->impulse.z};
    a->impulse = (CombatPoint){0};
    int flat = mul(a->recoil,cosLerp(a->recoilPitch*8));
    int yaw = a->recoilYaw;
    if (flat < 0) {
        flat = -flat;
        yaw ^= 2048;
    }
    CombatPoint v = {mul(flat,sinLerp(yaw*8)),mul(a->recoil,sinLerp(a->recoilPitch*8)),
                     mul(flat,cosLerp(yaw*8))};
    if (magnitude(impulse)) {
        v.x += impulse.x;
        v.y += impulse.y;
        v.z += impulse.z;
    }
    if (!(v.x | v.y | v.z)) {
        a->recoil = a->recoilPitch = 0;
        a->recoilYaw = a->rotation.y;
        return;
    }
    move(a,tracks,v,dt);
    a->recoilYaw = fixedAngle(v.x,v.z);
    a->recoilPitch = fixedAngle(v.y,root(mul(v.x,v.x)+mul(v.z,v.z)));
    int speed = magnitude(v);
    a->recoil = speed < 6*dt ? 0 : speed-6*dt;
}

void airFly(AirScreamer *a, AirFlight *flight, const AirTracks *tracks,
            const CollisionCeilings *ceilings, int dt)
{
    if (dt <= 0 || flight->flags < 0 || (flight->flags & (1<<29)) || !airPosture(a)) return;
    steer(a,flight,dt);
    CombatPoint v = {mul(a->speed,sinLerp(a->heading*8)),a->fall,mul(a->speed,cosLerp(a->heading*8))};
    v = move(a,tracks,v,dt);
    a->flags &= ~(1<<29);
    if (airPosture(a) == 3 && mul(v.x,v.x)+mul(v.z,v.z) < 2007) a->flags |= 1<<29;
    // MAP2_S00 0x800E0D68 reads scratch +0x120 (field_11C.vy).
    a->fall = v.y;
    recoil(a,tracks,dt);
    int ceiling = collisionCeiling(ceilings,a->pos.x,a->pos.z,0,0).height-a->top;
    if (a->pos.y < ceiling) a->pos.y = ceiling;
}
