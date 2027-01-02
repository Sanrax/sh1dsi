// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 bodyprog/chara/utils.c, func_8005CD38 and func_8005D50C.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "collision.h"
#include "enemy_internal.h"

static int squareQ6(int delta)
{
    int n = delta >> 6;
    return n*n;
}

static int horizontal(int x, int z)
{
    return 64*sqrt32(squareQ6(x)+squareQ6(z));
}

static bool visible(const AimScene *scene, int index)
{
    CombatCylinder body = scene->bodies[index];
    CombatPoint end = {body.x,scene->height[index],body.z};
    return collisionTrace(scene->from,end,scene->bodies,scene->count).actor == index;
}

// In the radial modes limit is an angle. For the displaced circles it is
// the forward offset in metres (Q12). Keep the signed shifts before squaring.
int aimSelect(const AimScene *scene, AimMode mode, int limit, int radius)
{
    struct Candidate { int index, score; bool down; } ranked[EnemySlotLimit];
    int count = 0;
    CombatPoint from = scene->from;
    int x = from.x, z = from.z;
    bool circle = mode == AimWeighted || mode == AimNearest;
    if (circle) {
        x += (limit*sinLerp(scene->yaw*8))>>12;
        z += (limit*cosLerp(scene->yaw*8))>>12;
    }
    for (int i = 0; i < scene->count; i++) {
        CombatCylinder body = scene->bodies[i];
        if (!body.radius) continue;
        int distance = squareQ6(x-body.x)+squareQ6(z-body.z);
        if (!circle) distance += squareQ6(from.y-scene->height[i]);
        if (distance > squareQ6(radius)) continue;
        int dx = body.x-from.x, dz = body.z-from.z;
        int bearing = combatDirection(dx,dz);
        int error = abs(enemyAngleDelta(scene->yaw,bearing));
        if (!circle && error > limit) continue;
        int score;
        if (mode == AimRight || mode == AimLeft) {
            if (i == scene->current) continue;
            score = enemyAngleDelta(bearing,scene->bearing);
            if (mode == AimLeft) score = -score;
            if (score < 0) continue;
        } else {
            // A valid existing lock takes precedence even behind an obstacle.
            if (i == scene->current) return i;
            if (mode == AimWeighted) score = squareQ6(horizontal(dx,dz))*error;
            else if (mode == AimNearest) score = horizontal(dx,dz);
            else score = abs(enemyAngleDelta(bearing,0));
        }
        ranked[count++] = (struct Candidate){i,score,scene->down[i]};
    }
    // The original tests visibility after each outer pass. Preserve swaps
    // even on a blocked candidate, since they can change later tie order.
    for (int i = 0; i < count; i++) {
        for (int j = i+1; j < count; j++) {
            struct Candidate a = ranked[i], b = ranked[j];
            if (a.down != b.down ? a.down : a.score > b.score) {
                ranked[i] = b;
                ranked[j] = a;
            }
        }
        if (visible(scene,ranked[i].index)) return ranked[i].index;
    }
    return -1;
}

// For the attack itself check closer bodies against the original line of
// aim in BOTH axes. A replacement never changes the reference angles.
int aimCloser(const AimScene *scene, int index)
{
    if (index < 0 || index >= scene->count) return -1;
    CombatPoint from = scene->from;
    CombatCylinder target = scene->bodies[index];
    int dx = target.x-from.x, dz = target.z-from.z;
    int closest = horizontal(dx,dz);
    int yaw = combatDirection(dx,dz);
    int pitch = combatDirection(closest,scene->height[index]-from.y);
    int best = index;
    for (int i = 0; i < scene->count; i++) {
        CombatCylinder body = scene->bodies[i];
        if (i == index || !body.radius) continue;
        dx = body.x-from.x;
        dz = body.z-from.z;
        int distance = horizontal(dx,dz);
        if (distance > closest || abs(enemyAngleDelta(combatDirection(dx,dz),yaw)) > 227 ||
            abs(enemyAngleDelta(combatDirection(distance,scene->height[i]-from.y),pitch)) > 227 ||
            !visible(scene,i)) continue;
        best = i;
        closest = distance;
    }
    return best;
}
