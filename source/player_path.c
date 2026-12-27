// SPDX-License-Identifier: GPL-3.0-only
// Player_PathWaypointExecute and sharedFunc_800CDAA8_0_s02, USA 1.1.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "fixed_angle.h"
#include "player_path.h"

static int difference(int from, int to)
{
    // Math_ShortestAngleGet reverses direction at exactly half a turn.
    int delta = to-from;
    return delta >= 2048 ? delta-4096 : delta <= -2048 ? delta+4096 : delta;
}

// SquareRoot0 normalizes the input to an eight-bit table index.
int playerVectorLength(int dx, int dz)
{
    unsigned square = dx*dx+dz*dz;
    if (square >= 256) {
        unsigned shift = 24 - (__builtin_clz(square) & ~1u);
        square = (square >> shift) << shift;
    }
    return sqrt32(square);
}

static int distance(const PlayerWaypoint *point, int x, int z)
{
    // Q12_2D_DISTANCE_SQR converts each signed difference to Q8 first.
    int dx = (x-point->x)>>4, dz = (z-point->z)>>4;
    return playerVectorLength(dx,dz);
}

static int bearing(const PlayerWaypoint *point, int x, int z)
{
    return fixedAngle(point->x-x, point->z-z)&4095;
}

void playerPathStart(PlayerPath *path, const PlayerWaypoint *points, unsigned count,
                     int finalAngle, PlayerAction move)
{
    *path = (PlayerPath){.points=points, .count=count, .finalAngle=finalAngle & 4095,
                         .move=move};
}

// Chara_PathWaypointExecute shares the same turn, distance and final
// facing decisions. Each actor applies its own movement after the decision.
void playerPathAdvance(PlayerPath *path, int x, int z, int *yaw, int dt)
{
    if (!path->count) return;
    const PlayerWaypoint *target = path->points+path->index;
    int delta;
    switch (path->step) {
    case 0:
        path->step++;
        break;
    case 1:
        if (x == target->x && z == target->z) {
            path->step = 6;
            break;
        }
        path->bearing = bearing(target,x,z);
        delta = difference(*yaw, path->bearing);
        if (abs(delta) < 64) {
            *yaw = path->bearing;
            path->step = 3;
        } else {
            path->action = delta < 0 ? PlayerScriptedTurnLeft : PlayerScriptedTurnRight;
            path->step++;
        }
        break;
    case 2:
        if (abs(difference(*yaw,path->bearing)) < 64) {
            *yaw = path->bearing;
            path->step++;
        }
        break;
    case 3:
        if (distance(target,x,z) < 38) {
            path->action = PlayerMove;
            path->step = 8;
        } else {
            path->action = path->move;
            path->step++;
        }
        break;
    case 4:
        path->distance = distance(target,x,z);
        path->step++;
        break;
    case 5: {
        bool last = path->index+1 == path->count;
        int heading = bearing(last ? target : target+1, x, z);
        delta = difference(*yaw, heading);
        // The original uses a signed comparison here, even on left turns.
        int step = (delta < 512 ? 32 : 256)*dt/136;
        if (abs(delta) < 64) *yaw = heading;
        else *yaw = (*yaw + (delta < 0 ? -step : step))&4095;
        int range = distance(target,x,z);
        if (range < (path->move == PlayerScriptedRun ? 76 : 38) ||
            (!last && range > path->distance)) {
            path->index++;
            path->step = last ? 6 : 4;
        }
        path->distance = range;
        break;
    }
    case 6:
        delta = difference(*yaw,path->finalAngle);
        if (abs(delta) < 64) {
            *yaw = path->finalAngle;
            path->step = 8;
        } else {
            path->action = delta < 0 ? PlayerScriptedTurnLeft : PlayerScriptedTurnRight;
            path->step++;
        }
        break;
    case 7:
        if (abs(difference(*yaw,path->finalAngle)) < 64) {
            *yaw = path->finalAngle;
            path->action = PlayerMove;
            path->step++;
        }
        break;
    case 8:
        path->action = PlayerMove;
        path->count = 0;
        break;
    }
}

void playerPathControl(PlayerPath *path, int x, int z, int *yaw, int *speed, int frame, int dt)
{
    if (path->count) {
        playerPathAdvance(path,x,z,yaw,dt);
        if (!path->count) *speed = 0;
    }
    int change = 1638*dt/136;
    if (path->action == PlayerScriptedRun) {
        if (*speed > 16384) {
            *speed -= change;
            if (*speed < 16384) *speed = 16384;
        } else {
            *speed += 3072*dt/136;
            if (*speed > 16384) *speed = 16384;
        }
    } else if (path->action == PlayerScriptedWalk) {
        if (*speed > 5734) {
            *speed -= 2*change;
            if (*speed < 5734) *speed = 5734;
        } else if (frame >= 2) {
            *speed += change;
            if (*speed > 5734) *speed = 5734;
        }
    } else {
        *speed = *speed > 2*change ? *speed-2*change : 0;
        int turn = path->action == PlayerScriptedTurnLeft ? -7 :
                   path->action == PlayerScriptedTurnRight ? 7 : 0;
        *yaw = (*yaw + ((turn*dt)>>4))&4095;
    }
}
