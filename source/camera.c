// SPDX-License-Identifier: GPL-3.0-only
// Adapted from vcSetNearRoadAryByCharaPos, vcGetBestNewCurNearRoad,
// vcSetCurNearRoadInVC_WORK, vcGetXZSumDistFromLimArea and vcRenewalCamData.
// Copyright (C) 2026 shdecompilations
#include "camera.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#ifdef ARM9
#include <nds.h>
#else
#include <math.h>
#endif

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Camera road data requires a little-endian target
#endif
_Static_assert(sizeof(CameraRoad) == 24, "USA camera road layout");

enum { RoadNormal, RoadEffect, RoadEvent, RoadTypes };
enum { RoadWarpIn = 2, RoadWarpOut = 4 };
enum { RoadNoEnemy = 32, RoadNearEnemy = 64, RoadMerge = 128 };
enum { NearRadius = 20*4096 };

bool cameraLoadRoads(FILE *file, unsigned map, CameraRoads *out)
{
    char magic[4];
    uint16_t version, count;
    out->count = 0;
    if (fread(magic, 1, 4, file) != 4 || memcmp(magic, "SHCR", 4) ||
        fread(&version, 2, 1, file) != 1 || version != 1 ||
        fread(&count, 2, 1, file) != 1 || !count || count > 256)
        return false;
    for (unsigned i = 0; i < count; i++) {
        uint16_t entry[2];
        if (fread(entry, 2, 2, file) != 2 || entry[1] > CameraMaxRoads) return false;
        if (entry[0] == map && entry[1]) {
            if (fread(out->roads, sizeof out->roads[0], entry[1], file) != entry[1]) return false;
            out->count = entry[1];
            return true;
        }
        if (fseek(file, entry[1] * (long)sizeof out->roads[0], SEEK_CUR)) return false;
    }
    return false;
}

static bool nearby(const CameraArea *area, int x, int z)
{
    return x+NearRadius >= area->minX*256 && x-NearRadius <= area->maxX*256 &&
           z+NearRadius >= area->minZ*256 && z-NearRadius <= area->maxZ*256;
}

static int edgeDistance(int min, int max, int coordinate)
{
    if (coordinate > max) return coordinate-max;
    if (coordinate < min) return min-coordinate;
    int fromMin = min-coordinate, fromMax = coordinate-max;
    return fromMin > fromMax ? fromMin : fromMax;
}

static int areaDistance(const CameraArea *area, int x, int z, bool canBeNegative)
{
    int dx = edgeDistance(area->minX*256, area->maxX*256, x);
    int dz = edgeDistance(area->minZ*256, area->maxZ*256, z);
    if (dx >= 0) return dx+(dz >= 0 ? dz : 0);
    if (dz >= 0) return dz;
    if (!canBeNegative) return 0;
    return dx > dz ? dx : dz;
}

static unsigned roadType(const CameraRoad *road) { return road->type >> 2 & 7; }

int cameraSelectRoad(const CameraRoads *map, int old, int x, int z, int heading, bool nearEnemy)
{
    const unsigned disabled = nearEnemy ? RoadNoEnemy : RoadNearEnemy;
    const unsigned searchOrder[] = {RoadEvent, RoadNormal, RoadEffect};
    int nearest[RoadTypes] = {CameraNoRoad, CameraNoRoad, CameraNoRoad};
    int distance[RoadTypes] = {INT_MAX, INT_MAX, INT_MAX};
    int oldDistance = INT_MAX;
    for (unsigned i = 0; i < map->count; i++) {
        const CameraRoad *road = &map->roads[i];
        if ((road->flags & disabled) ||
            !(nearby(&road->switching, x, z) || nearby(&road->movement, x, z)))
            continue;
        unsigned type = roadType(road);
        if (type >= RoadTypes) continue;
        int dist = areaDistance(&road->switching, x, z, road->flags & RoadMerge);
        if (dist <= distance[type]) {
            distance[type] = dist;
            nearest[type] = i;
        }
        if (i == (unsigned)old) oldDistance = dist;
    }

    int next = CameraNoRoad, nextDistance = INT_MAX;
    unsigned nextPriority = RoadNormal;
    for (unsigned i = 0; i < RoadTypes; i++) {
        unsigned type = searchOrder[i];
        int dist = distance[type];
        if (nearest[type] == CameraNoRoad) continue;
        if ((type > nextPriority && dist <= 0) ||
            (dist < nextDistance && (type >= nextPriority || nextDistance > 0))) {
            next = nearest[type];
            nextDistance = dist;
            nextPriority = type;
        }
    }

    if (oldDistance == INT_MAX || old == next) return next;
    const CameraRoad *prior = &map->roads[old];
    unsigned oldPriority = roadType(prior);
    int advantage = oldPriority == RoadEvent ? 614 : 1433;
    if (nextPriority < oldPriority && oldDistance < advantage*2) return old;
    if (oldPriority < nextPriority && nextDistance <= 0) return next;
    if (nextDistance >= oldDistance-advantage) return old;
    const CameraArea *area = &prior->movement;
    int axis = area->maxZ-area->minZ < area->maxX-area->minX ? 1024 : 0;
    int angle = (heading-axis) & 2047;
    if (angle > 1024) angle = 2048-angle;
    return oldDistance < 0 && angle < 227 ? old : next;
}

static unsigned lengthXZ(int x, int z)
{
    unsigned greatest = abs(x) > abs(z) ? abs(x) : abs(z);
    unsigned shift = greatest > 32767 ? 17-__builtin_clz(greatest) : 0;
    x >>= shift;
    z >>= shift;
    unsigned squared = x*x+z*z;
#ifdef ARM9
    return sqrt32(squared) << shift;
#else
    return (unsigned)sqrt(squared) << shift;
#endif
}

static int clamp(int value, int min, int max)
{
    return value < min ? min : value > max ? max : value;
}

static int multiply(int a, int b)
{
    return (int)((int64_t)a*b >> 12);
}

// vcMakeIdealCamPosUseVC_ROAD_DATA clamps the position inside the movement
// area with a one-metre inset. A narrow box on both axes always uses its centre.
static bool pointEye(const CameraRoad *road, int x, int z, int topY, CameraVector *out)
{
    const CameraArea *area = &road->movement;
    unsigned heightMode = road->type >> 5;
    if ((road->mode >> 4) != 0 || (heightMode != 3 && road->minY != road->maxY) ||
        area->maxX-area->minX > 32 || area->maxZ-area->minZ > 32)
        return false;
    *out = (CameraVector){(area->minX+area->maxX)*128, clamp(topY-1638, road->minY*256, road->maxY*256),
                          (area->minZ+area->maxZ)*128};
    // vcAdjTgtMvVecYByCurNearRoad narrows chase height near Harry.
    if (heightMode == 0) {
        int distance = lengthXZ(x-out->x, z-out->z);
        int range = distance > 1228 ? (distance-1228)/4 : 0;
        out->y = clamp(out->y, topY-1024-range, topY-1024+range);
    }
    return true;
}

CameraPose cameraPointWatch(const CameraRoad *road, CameraVector eye, int x, int z, int bottomY,
                            int headingSin, int headingCos)
{
    int watchRadius = (road->type & 3) < 2 ? 4096 : 10240;
    int reach = watchRadius == 4096 ? 4*4096 : 8*4096;
    int dx = x-eye.x, dz = z-eye.z;
    int distance = lengthXZ(dx, dz);
    int watchX = x+(watchRadius*headingSin >> 12);
    int watchZ = z+(watchRadius*headingCos >> 12);
    if (distance && distance < reach) {
        watchX += dx*(reach-distance)/distance;
        watchZ += dz*(reach-distance)/distance;
    }
    return (CameraPose){eye.x, eye.y, eye.z, watchX, bottomY+road->watchY*256, watchZ};
}

bool cameraPointChase(const CameraRoad *road, int x, int z, int bottomY, int topY,
                      int headingSin, int headingCos, CameraPose *out)
{
    CameraVector eye;
    if (!pointEye(road, x, z, topY, &eye)) return false;
    *out = cameraPointWatch(road, eye, x, z, bottomY, headingSin, headingCos);
    return true;
}

// vwRenewalXZVelocityToTargetPos accelerates along the camera ray,
// limits the forward speed near the target, and damps lateral velocity.
void cameraAdvanceEye(CameraMotion *motion, int dt)
{
    CameraVector *eye = &motion->eye, *velocity = &motion->velocity;
    int dx = motion->target.x-eye->x, dz = motion->target.z-eye->z;
    int dy = motion->target.y-eye->y;
    if (!(dx | dy | dz | velocity->x | velocity->y | velocity->z)) return;
    int distance = lengthXZ(dx, dz);
    int sx = distance ? (int)((int64_t)dx*4096/distance) : 0;
    int cz = distance ? (int)((int64_t)dz*4096/distance) : 4096;
    velocity->x += dt*10*sx >> 12;
    velocity->z += dt*10*cz >> 12;
    int speed = lengthXZ(velocity->x, velocity->z);
    if (speed > 6*4096) {
        velocity->x = velocity->x*(6*4096)/speed;
        velocity->z = velocity->z*(6*4096)/speed;
    }
    int forwardLimit = distance > 409 ? (distance-409)*4 : 0;
    int forward = multiply(velocity->x, sx)+multiply(velocity->z, cz);
    if (forward > forwardLimit) {
        velocity->x -= multiply(forward-forwardLimit, sx);
        velocity->z -= multiply(forward-forwardLimit, cz);
    }
    int lateral = multiply(velocity->x, cz)-multiply(velocity->z, sx);
    int change = clamp(lateral, -(forwardLimit/2), forwardLimit/2);
    change -= clamp(change, -12*dt, 12*dt);
    velocity->x += multiply(change-lateral, cz);
    velocity->z -= multiply(change-lateral, sx);

    velocity->y = clamp(velocity->y+(dy < 0 ? -3*dt : 3*dt), -2*4096, 2*4096);
    if (dy < 0 && velocity->y < dy*3) velocity->y = dy*3;
    if (dy >= 0 && velocity->y > dy*3) velocity->y = dy*3;
    eye->x += multiply(velocity->x, dt);
    eye->y += multiply(velocity->y, dt);
    eye->z += multiply(velocity->z, dt);
}

bool cameraTickPointChase(CameraMotion *motion, const CameraRoad *road, int x, int z, int topY,
                          int actorSpeed, int angularSpeed, int dt, bool farWatch)
{
    CameraVector ideal;
    if (!pointEye(road, x, z, topY, &ideal)) {
        motion->active = false;
        return false;
    }
    if (!motion->active || (motion->road != road &&
        ((road->flags & RoadWarpIn) || (motion->road->flags & RoadWarpOut)))) {
        *motion = (CameraMotion){.target = ideal, .eye = ideal, .road = road, .active = true};
        return true;
    }
    motion->road = road;
    if (farWatch) motion->target = ideal;
    int dx = ideal.x-motion->target.x, dz = ideal.z-motion->target.z;
    int distance = lengthXZ(dx, dz);
    int limit = multiply(clamp(actorSpeed+4096+abs(angularSpeed)*8, 9011, 6*4096), dt);
    if (distance > limit) {
        dx = (int)((int64_t)dx*limit/distance);
        dz = (int)((int64_t)dz*limit/distance);
    }
    motion->target.x += dx;
    motion->target.z += dz;
    motion->target.y = ideal.y;
    cameraAdvanceEye(motion, dt);
    return true;
}

bool cameraFarWatch(const CameraRoad *road, CameraVector actor, int headingSin, int headingCos,
                    CameraVector *watch)
{
    // The normal View binding looks ahead in chase and settle modes.
    // Enemy-aware targeting can supply a nearer point when actors share the camera.
    if ((road->mode >> 4) > 1) return false;
    const int distance[] = {11468, 22528, 40960, 40960};
    int reach = distance[road->type & 3];
    *watch = (CameraVector){actor.x+multiply(reach, headingSin), actor.y-3276,
                            actor.z+multiply(reach, headingCos)};
    return true;
}
