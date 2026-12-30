// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 Event_Update and Event_CollideObbCheck. Copyright (C) 2026 shdecompilations.
#ifndef SH1_MAP_TRIGGER_H
#define SH1_MAP_TRIGGER_H
#include <nds.h>
#include <stdlib.h>
#include "game_state.h"

typedef struct { int32_t x; int16_t y; uint8_t a, b; int32_t z; } MapPoint;
_Static_assert(sizeof(MapPoint) == 12, "map trigger layout");

// Event_CollideObbFacingCheck intersects a half-metre ray with the
// oriented edge. Map headings use 256 units per turn, widths use 1/16 m.
static inline bool mapTriggerEdge(int x, int z, int yaw, const MapPoint *p)
{
    int width = p->b*256;
    int64_t dx = (int64_t)p->x-x, dz = (int64_t)p->z-z;
    if (llabs(dx) > width+2048 || llabs(dz) > width+2048) return false;
    int nx = -sinLerp(p->a*128), nz = -cosLerp(p->a*128);
    int rayX = sinLerp(yaw*8)/2, rayZ = cosLerp(yaw*8)/2;
    int reach = nx*rayX+nz*rayZ;
    int64_t distance = dx*nx+dz*nz;
    return reach > 0 && distance >= 0 && distance <= reach &&
           llabs(dx*rayZ-dz*rayX)*4096 <= (int64_t)width*reach;
}

static inline bool mapTriggerFacing(const GameState *state, const MapPoint *p)
{
    return mapTriggerEdge(state->x, state->z, state->yaw, p);
}

enum { MapTriggerBox = 1, MapTriggerOriented = 4 };

static inline bool mapTriggerContains(const GameState *state, int x, int z, unsigned type,
                                      uint8_t param0, uint8_t param1)
{
    int64_t dx = (int64_t)state->x-x, dz = (int64_t)state->z-z;
    if (type == MapTriggerBox)
        return llabs(dx) <= param0*1024 && llabs(dz) <= param1*1024;
    int width = param1*256;
    if (type != MapTriggerOriented || llabs(dx) > 2*width || llabs(dz) > 2*width) return false;
    int s = sinLerp(-128*param0), c = cosLerp(-128*param0);
    int depth = (-dx*s+dz*c)>>12;
    return (unsigned)depth <= 4*4096 && llabs((dx*c+dz*s)>>12) <= width;
}
#endif
