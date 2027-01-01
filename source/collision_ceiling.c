// SPDX-License-Identifier: GPL-3.0-only
// USA Collision_NearbyTriggersGet, Collision_TriggerQuery and Vw_LineSegmentIntersectionCheck.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <limits.h>
#include <stdlib.h>
#include "collision_ceiling.h"

bool collisionCeilingsRead(CollisionCeilings *map, FILE *file)
{
    uint16_t count;
    if (fread(&count,sizeof count,1,file) != 1 || count > 200 ||
        fread(map->regions,sizeof(CeilingRegion),count,file) != count) return false;
    for (unsigned i = 0; i < count; i++) {
        const CeilingRegion *r = &map->regions[i];
        if (r->x < -512 || r->x > 511 || r->z < -512 || r->z > 511 ||
            !r->width || !r->depth || r->width > 15 || r->depth > 15 ||
            r->height > -6144 || r->height < -20480 || r->height%2048) return false;
    }
    map->count = count;
    map->nearby = 0;
    map->playerX = map->playerZ = INT_MIN;
    return true;
}

void collisionCeilingsSelect(CollisionCeilings *map, int playerX, int playerZ)
{
    if (playerX == map->playerX && playerZ == map->playerZ) return;
    map->playerX = playerX;
    map->playerZ = playerZ;
    map->nearby = 0;
    for (unsigned i = 0; i < map->count; i++) {
        const CeilingRegion *r = &map->regions[i];
        if ((unsigned)(playerX-(r->x-16)*4096) <= (r->width+32u)*4096 &&
            (unsigned)(playerZ-(r->z-16)*4096) <= (r->depth+32u)*4096) {
            map->active[map->nearby++] = i;
            if (map->nearby == sizeof map->active) break;
        }
    }
}

static int crossing(int16_t along, int16_t across, int16_t edge, int16_t low, int16_t high)
{
    if (!across || (across > 0 ? edge < 0 : edge > 0) || abs(edge) > abs(across)) return 4096;
    int alpha = edge*4096/across;
    int position = (along*alpha)>>12;
    return position < low || position > high ? 4096 : alpha;
}

CeilingHit collisionCeiling(const CollisionCeilings *map, int x, int z, int dx, int dz)
{
    CeilingHit result = {32*4096,-16*4096};
    int best = 4096;
    for (unsigned j = 0; j < map->nearby; j++) {
        const CeilingRegion *r = &map->regions[map->active[j]];
        int x0 = r->x*4096-x, x1 = x0+r->width*4096;
        int z0 = r->z*4096-z, z1 = z0+r->depth*4096;
        // The original rejects a segment only when both axes miss.
        if (((x0 >= 0 && x0 >= dx) || (x1 <= 0 && x1 <= dx)) &&
            ((z0 >= 0 && z0 >= dz) || (z1 <= 0 && z1 <= dz))) continue;
        if (x0 <= 0 && x1 >= 0 && z0 <= 0 && z1 >= 0) return (CeilingHit){0,r->height};
        int a = crossing(dx>>4,dz>>4,(dz >= 0 ? z0 : z1)>>4,x0>>4,x1>>4);
        int b = crossing(dz>>4,dx>>4,(dx >= 0 ? x0 : x1)>>4,z0>>4,z1>>4);
        int alpha = a < b ? a : b;
        if (alpha >= best) continue;
        best = alpha;
        result.height = r->height;
        if (!best) break;
    }
    if (best < 4096) {
        // vwRet3DLength scales the components before taking their magnitude.
        int mag = abs(dx) > abs(dz) ? abs(dx) : abs(dz);
        int shift = mag < 4*4096 ? 0 : mag < 64*4096 ? 4 : mag < 1024*4096 ? 8 : 12;
        dx >>= shift;
        dz >>= shift;
        int length = sqrt32(dx*dx+dz*dz)<<shift;
        result.distance = (int)(((int64_t)length*best)>>12);
    }
    return result;
}
