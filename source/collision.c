// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 shdecompilations
// Local XZ collision. Edges and tangent vectors
// come from the IPD splits used by the original character query.
#include <limits.h>
#include <nds.h>
#include <stdlib.h>
#include "collision.h"
#include "room_contract.h"
#include "game_state.h"
#include "inspection.h"
#include "boiler_gate.h"
#include "drawbridge.h"
#include "shotgun_stall.h"

typedef struct {
    int ax, az, bx, bz;
    int16_t tx, tz, ay, by;
} Edge;
static Edge edges[CollisionEdgeLimit];
static unsigned edgeCount, heightEdgeCount;
// Controller IDs in tools/room.py. Controlled IPD splits precede the
// static walls, so a state change needs no reload or per-wall dispatch.
enum { StallDoor = 1, BoilerGate, RaisedSpan };
static bool (*const passageOpen[])(void) = {
    [StallDoor] = shotgunStallOpened,
    [BoilerGate] = boilerGateOpened,
    [RaisedSpan] = drawbridgeLowered,
};
typedef struct { uint8_t controller, count; } Passage;
static Passage barrier;

static unsigned firstEdge(void)
{
    return barrier.count && passageOpen[barrier.controller]() ? barrier.count : 0;
}

typedef struct { int x, z, radius, height; bool hasHeight; } ObstacleCylinder;
static ObstacleCylinder cylinders[CollisionCylinderLimit];
static unsigned cylinderCount;
typedef struct { int16_t x, z; } FloorCorner;
typedef struct { int16_t refX, height, refZ, slopeX, slopeZ; } FloorEquation;
typedef struct {
    FloorCorner corner[8];
    FloorEquation equation;
    uint8_t corners;
} FloorPlane;
_Static_assert(sizeof(FloorCorner) == 4 && sizeof(FloorEquation) == 10, "floor plane layout");
static FloorPlane floorPlanes[14];
static unsigned floorPlaneCount;
static int floorMaxZ;
static bool groundPlanes;
static RoomId floorPlaneRoom;
enum { StreetCells = 160, StreetPlanes = 84, StreetChunkQ8 = 40*256 };
static struct {
    int x, z; // Q8, relative to the sector origin.
    FloorEquation planes[StreetPlanes];
    uint8_t types[StreetPlanes];
    uint8_t cells[StreetCells*StreetCells];
} streetFloor[4]; // Four neighboring IPDs at an exterior intersection.
static unsigned streetFloorCount;
enum { Radius = 1228 }; // Harry's 0.3-metre outer cylinder, Q12.

static int crossEdge(FloorCorner a, FloorCorner b, int x, int z)
{
    return (b.x-a.x)*(z-a.z) - (b.z-a.z)*(x-a.x);
}

static bool loadFloorPlanes(RoomInput *input, FloorLayout layout, int maxZ)
{
    enum { Capacity = sizeof floorPlanes/sizeof floorPlanes[0] };
    uint16_t count;
    if (roomRead(&count, sizeof count, 1, input) != 1 || !count || count > Capacity)
        return false;
    for (unsigned i = 0; i < count; i++) {
        FloorPlane *plane = &floorPlanes[i];
        if (roomRead(&plane->corners, 1, 1, input) != 1 ||
            plane->corners < 3 || plane->corners > sizeof plane->corner/sizeof plane->corner[0] ||
            roomRead(plane->corner, sizeof(FloorCorner), plane->corners, input) != plane->corners ||
            roomRead(&plane->equation, sizeof(FloorEquation), 1, input) != 1)
            return false;
    }
    for (unsigned i = 0; i < count; i++) {
        const FloorPlane *plane = &floorPlanes[i];
        const FloorEquation *eq = &plane->equation;
        if (abs(eq->refX) > 5120 || abs(eq->refZ) > maxZ ||
            abs(eq->slopeX) > 4096 || abs(eq->slopeZ) > 4096) return false;
        for (unsigned j = 0; j < plane->corners; j++) {
            if (abs(plane->corner[j].x) > 5120 || abs(plane->corner[j].z) > maxZ)
                return false;
        }
        for (unsigned j = 0; j < plane->corners; j++) {
            const FloorCorner a = plane->corner[j];
            const unsigned end = (j+1 == plane->corners) ? 0 : j+1;
            for (unsigned k = 0; k < plane->corners; k++) {
                if (k != j && k != end &&
                    crossEdge(a, plane->corner[end], plane->corner[k].x, plane->corner[k].z) <= 0)
                    return false;
            }
        }
    }
    floorPlaneCount = count;
    floorMaxZ = maxZ;
    groundPlanes = layout == CountedGroundPlanes;
    return true;
}

bool collisionLoad(RoomInput *input, RoomId room, EdgeLayout edgeLayout, FloorLayout floorLayout,
                   RoomOrigin origin)
{
    cylinderCount = 0;
    streetFloorCount = 0;
    floorPlaneCount = 0;
    Passage passage = {0};
    uint16_t count;
    if (roomRead(&count, sizeof count, 1, input) != 1) return false;
    if (count & 0x8000) {
        count &= 0x7fff;
        if (edgeLayout < HeightEdges ||
            roomRead(&passage, sizeof passage, 1, input) != 1 ||
            !passage.controller || passage.controller >= sizeof passageOpen/sizeof passageOpen[0] ||
            !passage.count || passage.count >= count) return false;
    }
    if (!count || count > sizeof edges/sizeof edges[0]) return false;
    edgeCount = count;
    heightEdgeCount = edgeLayout >= HeightEdges ? count : 0;
    unsigned wordsPerEdge = heightEdgeCount ? 8 : 6;
    // MAP2_S00 includes seam endpoints up to 10,767 Q8 units from the centre.
    bool street = roomStorage(room) != RoomFlat;
    int maxZ = street ? StreetExtentQ8*16 : 21*4096;
    int maxX = street ? StreetExtentQ8*16 : 17*4096;
    for (unsigned i = 0; i < edgeCount; i++) {
        int16_t in[8] = {0};
        if (roomRead(in, sizeof in[0], wordsPerEdge, input) != wordsPerEdge) return false;
        Edge *e = &edges[i];
        *e = (Edge){in[0]*16, in[1]*16, in[2]*16, in[3]*16, in[4], in[5], in[6], in[7]};
        if (abs(e->ax) > maxX || abs(e->az) > maxZ ||
            abs(e->bx) > maxX || abs(e->bz) > maxZ ||
            abs(e->tx) > 4096 || abs(e->tz) > 4096 ||
            (e->ax == e->bx && e->az == e->bz))
            return false;
        if (heightEdgeCount && (e->ax-e->bx)*e->tx + (e->az-e->bz)*e->tz <= 0)
            return false;
        e->ax += origin.x;
        e->bx += origin.x;
        e->az += origin.z;
        e->bz += origin.z;
    }
    uint16_t n;
    if (roomRead(&n, sizeof n, 1, input) != 1 || n > sizeof cylinders/sizeof cylinders[0])
        return false;
    cylinderCount = n;
    if (n) {
        int maxRadius = 512;
        int cylinderX = street ? maxX/16 : 5120;
        int cylinderZ = street ? maxZ/16 : 5120;
        bool hasHeight = edgeLayout == HeightEdgesAndCylinders;
        unsigned words = hasHeight ? 4 : 3;
        for (unsigned i = 0; i < cylinderCount; i++) {
            int16_t in[4] = {0};
            if (roomRead(in, sizeof in[0], words, input) != words || abs(in[0]) > cylinderX || abs(in[1]) > cylinderZ ||
                in[2] <= 0 || in[2] > maxRadius) return false;
            cylinders[i] = (ObstacleCylinder){origin.x+16*in[0], origin.z+16*in[1],
                                             Radius+16*in[2], 16*in[3], hasHeight};
        }
    }
    if (street) {
        uint16_t floors;
        if (roomRead(&floors, sizeof floors, 1, input) != 1 ||
            !floors || floors > sizeof streetFloor/sizeof streetFloor[0])
            return false;
        streetFloorCount = floors;
        for (unsigned i = 0; i < streetFloorCount; i++) {
            struct { int16_t x, z; uint16_t n; } floor;
            if (roomRead(&floor, sizeof floor, 1, input) != 1 ||
                abs(floor.x) > StreetChunkQ8 || abs(floor.z) > StreetChunkQ8 ||
                !floor.n || floor.n > StreetPlanes ||
                roomRead(streetFloor[i].planes, sizeof(FloorEquation), floor.n, input) != floor.n ||
                roomRead(streetFloor[i].types, 1, floor.n, input) != floor.n ||
                roomRead(streetFloor[i].cells, sizeof streetFloor[i].cells, 1, input) != 1)
                return false;
            for (unsigned j = 0; j < floor.n; j++)
                if (streetFloor[i].types[j] > 31) return false;
            streetFloor[i].x = floor.x;
            streetFloor[i].z = floor.z;
            for (unsigned j = 0; j < sizeof streetFloor[i].cells; j++)
                if (streetFloor[i].cells[j] != 255 && streetFloor[i].cells[j] >= floor.n)
                    return false;
        }
    }
    int floorZ = maxZ/16;
    if (floorLayout != NoFloorData && !loadFloorPlanes(input, floorLayout, floorZ)) return false;
    floorPlaneRoom = room;
    barrier = passage;
    // Actor collision stops at the closed leaves. The facing ray can still
    // cross the threshold, and a room transition spawns beyond the radius.
    for (unsigned i = 0; i < roomDoorCount; i++) {
        const Door *d = roomDoor(i);
        if (d->room != room) continue;
        if (edgeCount == sizeof edges/sizeof edges[0]) return false;
        int tx = d->oblique ? cosLerp(d->oblique*128) : d->nz*4096;
        int tz = d->oblique ? -sinLerp(d->oblique*128) : -d->nx*4096;
        int halfX = tx*d->halfWidth/4096, halfZ = tz*d->halfWidth/4096;
        edges[edgeCount++] = (Edge){d->x+halfX, d->z+halfZ, d->x-halfX, d->z-halfZ,
                                    tx, tz, 0, 0};
    }
    return true;
}

static bool floorContains(const FloorPlane *plane, int x, int z)
{
    FloorCorner previous = plane->corner[plane->corners-1];
    for (unsigned i = 0; i < plane->corners; i++) {
        FloorCorner next = plane->corner[i];
        if (crossEdge(previous, next, x, z) < 0) return false;
        previous = next;
    }
    return true;
}

// A missing grid cell is distinct from a valid floor at y=0. Indoor
// polygons can describe just the stairs, with level ground outside.
static Floor supportAt(int x, int z)
{
    RoomId room = roomCurrent();
    if (streetFloorCount) {
        RoomOrigin origin = roomOrigin();
        int sectorX = (x-origin.x) >> 4, sectorZ = (z-origin.z) >> 4;
        for (unsigned i = 0; i < streetFloorCount; i++) {
            int localX = sectorX-streetFloor[i].x, localZ = sectorZ-streetFloor[i].z;
            if ((unsigned)localX >= StreetChunkQ8 || (unsigned)localZ >= StreetChunkQ8) continue;
            unsigned index = streetFloor[i].cells[(localZ >> 6)*StreetCells + (localX >> 6)];
            if (index == 255) break;
            const FloorEquation *eq = &streetFloor[i].planes[index];
            int y = eq->height + ((eq->slopeX*(localX-eq->refX)) >> 12) +
                    ((eq->slopeZ*(localZ-eq->refZ)) >> 12);
            return (Floor){16*y, eq->slopeX, eq->slopeZ, streetFloor[i].types[index]};
        }
        return (Floor){.height = INT_MAX};
    }
    if (floorPlaneCount && room == floorPlaneRoom) {
        RoomOrigin origin = roomOrigin();
        int localX = (x >> 4) - (origin.x >> 4), localZ = (z >> 4) - (origin.z >> 4);
        if (abs(localX) > 5120 || abs(localZ) > floorMaxZ) return (Floor){0};
        // Raised surfaces compete with the implicit y=0 ground. Authored
        // ground planes also cover floors below that datum (positive Y).
        Floor floor = {.height = groundPlanes ? INT_MAX : 0};
        for (unsigned i = 0; i < floorPlaneCount; i++) {
            const FloorPlane *plane = &floorPlanes[i];
            if (!floorContains(plane, localX, localZ)) continue;
            const FloorEquation *eq = &plane->equation;
            int height = eq->height + ((eq->slopeX*(localX-eq->refX)) >> 12) +
                         ((eq->slopeZ*(localZ-eq->refZ)) >> 12);
            if (height*16 < floor.height)
                floor = (Floor){.height = height*16, .slopeX = eq->slopeX, .slopeZ = eq->slopeZ};
        }
        return floor.height == INT_MAX ? (Floor){0} : floor;
    }
    if (room == FirstFloor) {
        // SC0201 surfaces 8/9 lead upstairs, while 4/7 descend south of
        // the dividing wall. Both slopes use the original Q8 reference point.
        int localX = (x >> 4) - 20480, localZ = (z >> 4) - 10240;
        if (z >= 181248 && z <= 194832 && x >= 449328) {
            if (x >= 459040) return (Floor){.height = -409*16};
            return (Floor){.height = (-205 + ((-2753*(localX-7906)) >> 12))*16, .slopeX = -2753};
        }
        if (z >= 162976 && z <= 180896 && x >= 449328) {
            if (x >= 459088) return (Floor){.height = 412*16};
            int y = 204 + ((2778*(localX-7908)) >> 12) + ((5*(localZ-506)) >> 12);
            return (Floor){.height = y*16, .slopeX = 2778};
        }
        return (Floor){.height = -16};
    }
    if (room == Infirmary) return (Floor){.height = -48};
    if (room == NorthHall || room == OtherworldUpperNorthHall || room == OtherworldUpperSouthHall)
        return (Floor){.height = -16};
    if (room != EastCorridor)
        return (Floor){.height = room == SchoolCorridor ? 48 : 0};
    // SCFE01 surfaces 11 and 12. The walls confine Harry to the stair
    // footprint. Evaluate the ramp in the same Q8 chunk space as the IPD.
    if (z >= 168000 && z <= 184720 && x >= -188240) return (Floor){.height = 6560};
    if (z >= 168000 && z <= 181376 && x >= -198080 && x < -188240) {
        int y = 204 + ((2731*((x >> 4) + 20480 - 8407)) >> 12);
        return (Floor){.height = y > 0 ? y*16 : 0, .slopeX = 2731};
    }
    return (Floor){0};
}

Floor collisionFloor(int x, int z)
{
    Floor floor = supportAt(x, z);
    return floor.height == INT_MAX ? (Floor){0} : floor;
}

static int edgeHeight(const Edge *e, int alongA, int alongB)
{
    if (e->ay == e->by || alongA >= 0) return e->ay;
    if (alongB <= 0) return e->by;
    // Projected distance from A and segment length, both in Q8.
    int distance = (-alongA) >> 16;
    int length = (alongB-alongA) >> 16;
    return length ? e->ay + (e->by-e->ay)*distance/length : e->ay;
}

static bool pushFromEdge(const Edge *e, int *x, int *z, int feet, bool hasHeight, int radius)
{
    int fromAX = *x-e->ax, fromAZ = *z-e->az;
    int fromBX = *x-e->bx, fromBZ = *z-e->bz;
    if ((fromAX > radius && fromBX > radius) || (fromAX < -radius && fromBX < -radius) ||
        (fromAZ > radius && fromBZ > radius) || (fromAZ < -radius && fromBZ < -radius))
        return false;

    int alongA = fromAX*e->tx + fromAZ*e->tz;
    int alongB = fromBX*e->tx + fromBZ*e->tz;
    int nx, nz, distance;
    if (alongB < 0 || alongA > 0) {
        // Beyond the segment, use its rounded end.
        int dx = fromBX, dz = fromBZ;
        if (alongA > 0) {
            dx = fromAX;
            dz = fromAZ;
        }
        if (abs(dx) >= radius || abs(dz) >= radius) return false;
        distance = sqrt32(dx*dx + dz*dz);
        if (distance >= radius || !distance) return false;
        nx = dx*4096/distance;
        nz = dz*4096/distance;
    } else {
        nx = -e->tz;
        nz = e->tx;
        int side = (fromBX*nx + fromBZ*nz) >> 12;
        distance = abs(side);
        if (distance >= radius) return false;
        if (side < 0) { nx = -nx; nz = -nz; }
    }
    // An edge below the actor's feet cannot push the ground collision circle.
    if (hasHeight && feet < edgeHeight(e, alongA, alongB)) return false;
    *x += (nx*(radius-distance)) >> 12;
    *z += (nz*(radius-distance)) >> 12;
    return true;
}

static bool pushFromCylinder(const ObstacleCylinder *c, int *x, int *z, int height, int radius)
{
    int limit = c->radius+radius-Radius;
    int dx = *x-c->x, dz = *z-c->z;
    if (abs(dx) >= limit || abs(dz) >= limit) return false;
    int distance = sqrt32(dx*dx + dz*dz);
    if (distance >= limit || !distance) return false;
    // Collision_CylinderObstacleIntersectDepthSet ignores a cylinder
    // beneath the actor, including the support posts below Orridge stairs.
    if (c->hasHeight && height < c->height+distance-(c->radius-Radius)) return false;
    *x += dx*(limit-distance)/distance;
    *z += dz*(limit-distance)/distance;
    return true;
}

static const Edge *traceWall(CombatPoint from, CombatPoint to, CombatPoint *hit, int *height);

static bool tryStep(int *worldX, int *worldZ, int dx, int dz, int floorHeight, int radius, int support)
{
    int x = *worldX + dx, z = *worldZ + dz;
    int feet = floorHeight >> 4;
    unsigned first = firstEdge();
    // A separation push can cross a wall before the endpoint test below.
    // As in USA func_8006A4A8 / func_8006D01C, keep the tangential part of
    // the remaining motion at contact. Only a move of at least one radius
    // can take a separated centre across the split.
    if (radius > 0 && abs(dx)+abs(dz) >= radius) {
        CombatPoint from = {*worldX, floorHeight, *worldZ}, hit;
        // The slide can still meet a second split at a corner.
        for (unsigned pass = 0; pass < 2; pass++) {
            const Edge *wall = traceWall(from, (CombatPoint){x, floorHeight, z}, &hit, NULL);
            if (!wall) break;
            int nx = -wall->tz, nz = wall->tx;
            if ((x-from.x)*nx + (z-from.z)*nz > 0) { nx = -nx; nz = -nz; }
            int distance = ((x-hit.x)*nx + (z-hit.z)*nz) >> 12;
            x += (nx*(radius-distance)) >> 12;
            z += (nz*(radius-distance)) >> 12;
        }
    }
    bool body = roomCurrent() == OtherworldLockerRoom && (lockerFlags() & LockerBodyFell);
    // DEAD lies across part of the west aisle. Rotate its source offset 90 degrees.
    static const ObstacleCylinder lockerBody = {.x = -248299, .z = 84746, .radius = Radius+1351};
    // The largest walking step is under five centimetres. A second pass
    // resolves adjacent segments when sliding into a corner.
    for (unsigned pass = 0; pass < 2; pass++) {
        bool contact = false;
        for (unsigned i = first; i < edgeCount; i++)
            contact |= pushFromEdge(&edges[i], &x, &z, feet, i < heightEdgeCount, radius);
        for (unsigned i = 0; i < cylinderCount; i++)
            contact |= pushFromCylinder(&cylinders[i], &x, &z, floorHeight, radius);
        if (body) contact |= pushFromCylinder(&lockerBody, &x, &z, floorHeight, radius);
        if (!contact) break;
    }
    // Collision_WallResponse uses a half-metre wall threshold. Apply it
    // after contact resolution so a corner or actor push cannot skip a lip.
    // A spawn beyond the mesh must still be able to move back onto it.
    if (support != INT_MAX) {
        int next = supportAt(x, z).height;
        if (next == INT_MAX || abs(next-support) > 2048) return false;
    }
    *worldX = x;
    *worldZ = z;
    return true;
}

void collisionMoveFlying(int *worldX, int *worldZ, int dx, int dz, int bottom, int radius)
{
    // Keep height-tested walls and props, but a flyer does not need walkable ground.
    tryStep(worldX, worldZ, dx, dz, bottom, radius, INT_MAX);
}

void collisionMoveActor(int *worldX, int *worldZ, int dx, int dz, int floorHeight, int radius)
{
    // An animated cylinder's bottom can differ from the supporting floor.
    int support = INT_MAX;
    if (streetFloorCount || floorPlaneCount || floorPlaneRoom == FirstFloor || floorPlaneRoom == EastCorridor)
        support = supportAt(*worldX, *worldZ).height;
    if (tryStep(worldX, worldZ, dx, dz, floorHeight, radius, support) || !dx || !dz) return;
    // Slide along a ledge without bypassing the ordinary wall tests.
    if (!tryStep(worldX, worldZ, dx, 0, floorHeight, radius, support))
        tryStep(worldX, worldZ, 0, dz, floorHeight, radius, support);
}

void collisionMove(int *worldX, int *worldZ, int dx, int dz, int floorHeight)
{
    collisionMoveActor(worldX,worldZ,dx,dz,floorHeight,Radius);
}

static int64_t sideOf(int dx, int dz, int x, int z)
{
    return (int64_t)dx*z-(int64_t)dz*x;
}

static int crossingHeight(int first, int last, int64_t firstSide, int64_t lastSide)
{
    if (first == last) return first;
    int fraction = firstSide*4096/(firstSide-lastSide);
    return first+(int)((((int64_t)last-first)*fraction) >> 12);
}

static const Edge *traceWall(CombatPoint from, CombatPoint to, CombatPoint *hit, int *height)
{
    const Edge *wall = NULL;
    int nearest = 4097;
    int dx = to.x-from.x, dz = to.z-from.z;
    for (unsigned i = firstEdge(); i < edgeCount; i++) {
        const Edge *e = &edges[i];
        if ((e->ax > from.x && e->ax > to.x && e->bx > from.x && e->bx > to.x) ||
            (e->ax < from.x && e->ax < to.x && e->bx < from.x && e->bx < to.x) ||
            (e->az > from.z && e->az > to.z && e->bz > from.z && e->bz > to.z) ||
            (e->az < from.z && e->az < to.z && e->bz < from.z && e->bz < to.z)) continue;
        int64_t a = sideOf(dx, dz, e->ax-from.x, e->az-from.z);
        int64_t b = sideOf(dx, dz, e->bx-from.x, e->bz-from.z);
        if ((!a && !b) || (a < 0 && b < 0) || (a > 0 && b > 0)) continue;
        int64_t start = sideOf(e->bx-e->ax, e->bz-e->az, from.x-e->ax, from.z-e->az);
        int64_t end = sideOf(e->bx-e->ax, e->bz-e->az, to.x-e->ax, to.z-e->az);
        if (!((start < 0 && end >= 0) || (start > 0 && end <= 0))) continue;
        int top = INT_MIN;
        if (i < heightEdgeCount) {
            // Compare ray height at the intersection to the IPD split's top in Q8.
            int rayY = crossingHeight(from.y >> 4, to.y >> 4, start, end);
            top = crossingHeight(e->ay, e->by, a, b);
            if (rayY < top) continue;
        }
        if (!hit) return e;
        int fraction = start*4096/(start-end);
        if (fraction < nearest) {
            nearest = fraction;
            wall = e;
            if (height) *height = top == INT_MIN ? INT_MIN : top*16;
        }
    }
    if (!wall) return NULL;
    *hit = (CombatPoint){from.x + (int)(((int64_t)dx*nearest)>>12),
                        from.y + (int)((((int64_t)to.y-from.y)*nearest)>>12),
                        from.z + (int)(((int64_t)dz*nearest)>>12)};
    return wall;
}

bool collisionWallHit(CombatPoint from, CombatPoint to, CombatPoint *hit)
{
    return traceWall(from, to, hit, NULL) != NULL;
}

// Player_LowerBodyMoveStateGet checks two rising rays 0.2 m either
// side of Harry. Ignore glancing contacts and openings on either side.
RunObstacle collisionRunObstacle(CombatPoint feet, int sine, int cosine, int speed, bool *close)
{
    int reach = 3072 + speed/8, distance[2], height[2];
    *close = false;
    for (int i = 0; i < 2; i++) {
        int offset = i ? -819 : 819;
        CombatPoint start = {feet.x+((offset*cosine)>>12), feet.y-1638, feet.z-((offset*sine)>>12)};
        CombatPoint end = {start.x+((reach*sine)>>12), feet.y-4096-speed/16, start.z+((reach*cosine)>>12)};
        CombatPoint hit;
        if (!traceWall(start, end, &hit, &height[i])) return RunClear;
        distance[i] = ((hit.x-start.x)*sine+(hit.z-start.z)*cosine)>>12;
    }
    // The two hit depths differ by 0.4*tan(angle). The original accepts
    // normals within 20 degrees of head-on.
    if (abs(distance[0]-distance[1]) >= 596) return RunClear;
    *close = distance[0]+distance[1] <= 4096;
    return height[0] > feet.y-5324 ? RunLowObstacle : RunHighObstacle;
}

bool collisionBlocksLine(CombatPoint from, CombatPoint to)
{
    return collisionWallHit(from, to, NULL);
}

// Ray_GeomAndCharaTraceGetAlt, Collision_HitAlphaGet and func_8006EEB8.
// Keep the horizontal ray length and contact positions in Q8 as on the PS1.
typedef struct {
    CombatPoint start, delta;
    int length, dirX, dirZ;
} RaySegment;

static void traceCylinder(CollisionRay *hit, const RaySegment *s, CombatCylinder body, int index)
{
    bool actor = index >= 0;
    int x = (body.x>>4)-s->start.x, z = (body.z>>4)-s->start.z;
    int radius = body.radius>>4;
    if (radius <= 0 || abs(x) > abs(s->delta.x)+radius || abs(z) > abs(s->delta.z)+radius) return;
    int top = body.topY>>4, bottom = body.bottomY>>4;
    int y = s->start.y, end = y+s->delta.y;
    if ((y < top && end < top) || (y > bottom && end > bottom)) return;

    // gte_ldR13R21 negates the packed pair, including the low half's carry.
    int along = (x*s->dirX + z*s->dirZ)>>12;
    int side = (x*(-s->dirZ-(s->dirX != 0)) + z*s->dirX)>>12;
    if (abs(side) >= radius) return;
    int chordSq = radius*radius-side*side;
    int beyond = along < 0 ? -along : along > s->length ? along-s->length : 0;
    if (beyond >= radius || beyond*beyond >= chordSq || (!actor && along < 0)) return;
    int distance = along-(int)sqrt32(chordSq);
    int alpha = (distance*4096)/s->length;
    if (actor) {
        if (alpha < 0) alpha = 0;
        distance = (s->length*alpha)>>12;
    }
    if (hit->hit && distance*16 >= hit->distance) return;
    int height = y+((s->delta.y*alpha)>>12);
    if (height < top || height > bottom) {
        if (!actor || !s->delta.y) return;
        height = height < top ? top : bottom;
        alpha = (height-y)*4096/s->delta.y;
        if ((unsigned)alpha > 4096) return;
        int dx = x-((s->delta.x*alpha)>>12), dz = z-((s->delta.z*alpha)>>12);
        if (abs(dx) >= radius || abs(dz) >= radius || dx*dx+dz*dz >= radius*radius) return;
    }
    *hit = (CollisionRay){{16*(s->start.x+((s->delta.x*alpha)>>12)),16*height,
                           16*(s->start.z+((s->delta.z*alpha)>>12))},distance*16,top*16,true,index};
}

CollisionRay collisionTrace(CombatPoint from, CombatPoint to, const CombatCylinder *bodies, unsigned count)
{
    RaySegment s = {.start={from.x>>4,from.y>>4,from.z>>4},
                    .delta={(int16_t)((to.x-from.x)>>4),(int16_t)((to.y-from.y)>>4),
                            (int16_t)((to.z-from.z)>>4)}};
    int x = s.delta.x, z = s.delta.z;
    s.length = sqrt32((unsigned)(x*x)+z*z);
    CollisionRay result = {to,16*s.length,7680,false,-1}; // Ray_MissSet
    if (!s.length) return result;
    s.dirX = x*4096/s.length;
    s.dirZ = z*4096/s.length;
    CombatPoint end = {from.x+x*16,from.y+s.delta.y*16,from.z+z*16};
    if (traceWall(from,end,&result.point,&result.height)) {
        x = (result.point.x-from.x)>>4;
        z = (result.point.z-from.z)>>4;
        result.distance = 16*sqrt32((unsigned)(x*x)+z*z);
        result.hit = true;
    }
    for (unsigned i = 0; i < cylinderCount; i++) {
        const ObstacleCylinder *c = &cylinders[i];
        CombatCylinder body = {c->x,c->z,c->hasHeight ? c->height : INT_MIN,INT_MAX,c->radius-Radius};
        traceCylinder(&result,&s,body,-1);
    }
    for (unsigned i = 0; i < count; i++) traceCylinder(&result,&s,bodies[i],i);
    return result;
}
