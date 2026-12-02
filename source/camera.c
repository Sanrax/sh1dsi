// SPDX-License-Identifier: GPL-3.0-only
// Adapted from vcSetNearRoadAryByCharaPos, vcGetBestNewCurNearRoad,
// vcSetCurNearRoadInVC_WORK and vcGetXZSumDistFromLimArea.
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

// vcMakeIdealCamPosUseVC_ROAD_DATA clamps the position inside the movement
// area with a one-metre inset. A narrow box on both axes always uses its centre.
bool cameraPointChase(const CameraRoad *road, int x, int z, int bottomY, int topY,
                      int headingSin, int headingCos, CameraPose *out)
{
    const CameraArea *area = &road->movement;
    if ((road->mode >> 4) != 0 || (road->type >> 5) != 3 ||
        area->maxX-area->minX > 32 || area->maxZ-area->minZ > 32)
        return false;

    int eyeX = (area->minX+area->maxX)*128;
    int eyeZ = (area->minZ+area->maxZ)*128;
    int eyeY = topY-1638;
    if (eyeY < road->minY*256) eyeY = road->minY*256;
    if (eyeY > road->maxY*256) eyeY = road->maxY*256;

    int watchRadius = (road->type & 3) < 2 ? 4096 : 10240;
    int reach = watchRadius == 4096 ? 4*4096 : 8*4096;
    int dx = x-eyeX, dz = z-eyeZ, distance = 0;
    if (abs(dx) < reach && abs(dz) < reach) {
        unsigned squared = dx*dx+dz*dz;
#ifdef ARM9
        distance = sqrt32(squared);
#else
        distance = (int)sqrt(squared);
#endif
    }
    int watchX = x+(watchRadius*headingSin >> 12);
    int watchZ = z+(watchRadius*headingCos >> 12);
    if (distance && distance < reach) {
        watchX += dx*(reach-distance)/distance;
        watchZ += dz*(reach-distance)/distance;
    }
    *out = (CameraPose){eyeX, eyeY, eyeZ, watchX, bottomY+road->watchY*256, watchZ};
    return true;
}
