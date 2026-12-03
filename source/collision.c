// Local XZ collision on the school floors. Edges and tangent vectors
// come from the IPD splits used by the original character query.
#include <limits.h>
#include <nds.h>
#include "collision.h"
#include "game_state.h"
#include "inspection.h"
#include "boiler_gate.h"
#include "drawbridge.h"
#include "shotgun_stall.h"

typedef struct {
    int ax, az, bx, bz;
    int16_t tx, tz, ay, by;
} Edge;
static Edge edges[272]; // Exterior boundaries and obstacles, plus door planes.
static unsigned edgeCount, heightEdgeCount;
typedef struct { int x, z, radius, height; bool hasHeight; } ObstacleCylinder;
static ObstacleCylinder cylinders[56];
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
static SchoolRoom floorPlaneRoom;
enum { StreetCells = 160, StreetPlanes = 84, StreetChunkQ8 = 40*256 };
static struct {
    int x, z; // Q8, relative to the sector origin.
    FloorEquation planes[StreetPlanes];
    uint8_t cells[StreetCells*StreetCells];
} streetFloor[2];
static unsigned streetFloorCount;
enum { Radius = 1228 }; // Harry's 0.3-metre outer cylinder, Q12.

static int crossEdge(FloorCorner a, FloorCorner b, int x, int z)
{
    return (b.x-a.x)*(z-a.z) - (b.z-a.z)*(x-a.x);
}

static bool loadFloorPlanes(RoomInput *input, FloorLayout layout, int maxZ)
{
    enum { Capacity = sizeof floorPlanes/sizeof floorPlanes[0] };
    bool counted = layout == CountedFloorPlanes || layout == CountedGroundPlanes;
    uint16_t count = 14; // SHY2 stores a fixed number of records.
    if (layout == LegacyWalkways) {
        // SHY1 stores only the rectangular or trapezoidal entrance walkways.
        struct { int16_t low0, high0, low1, high1, minZ, maxZ, y, z, slope; } old[4];
        if (roomRead(old, sizeof old, 1, input) != 1) return false;
        count = sizeof old/sizeof old[0];
        for (unsigned i = 0; i < count; i++) {
            floorPlanes[i] = (FloorPlane){
                .corner = {{old[i].low0, old[i].minZ}, {old[i].high0, old[i].minZ},
                           {old[i].high1, old[i].maxZ}, {old[i].low1, old[i].maxZ}},
                .equation = {.height = old[i].y, .refZ = old[i].z, .slopeZ = old[i].slope},
                .corners = 4
            };
        }
    } else {
        if (counted && roomRead(&count, sizeof count, 1, input) != 1) return false;
        if (!count || count > Capacity) return false;
        for (unsigned i = 0; i < count; i++) {
            FloorPlane *plane = &floorPlanes[i];
            plane->corners = 4;
            if (counted && roomRead(&plane->corners, 1, 1, input) != 1)
                return false;
            if (plane->corners < 3 || plane->corners > sizeof plane->corner/sizeof plane->corner[0] ||
                roomRead(plane->corner, sizeof(FloorCorner), plane->corners, input) != plane->corners ||
                roomRead(&plane->equation, sizeof(FloorEquation), 1, input) != 1)
                return false;
        }
    }
    for (unsigned i = 0; i < count; i++) {
        const FloorPlane *plane = &floorPlanes[i];
        const FloorEquation *eq = &plane->equation;
        if (abs(eq->refX) > 5120 || abs(eq->refZ) > maxZ ||
            (!counted && abs(eq->height) > 256) ||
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

static unsigned legacyEdgeCount(SchoolRoom room, EdgeLayout layout)
{
    switch (room) {
    case Infirmary: return 45;
    case FirstFloor: return layout == ExpandedEdges ? 51 : 39;
    case SouthHall: return layout == ExpandedEdges ? 47 : 43;
    case NorthHall: return 24;
    case UpperNorthHall: return 32;
    case ChemistryLab: return 30;
    case EquipmentRoom: return 32;
    case EastCorridor: return 43;
    case SchoolCorridor: return 20;
    case MusicRoom: return 51;
    default: return 0;
    }
}

bool collisionLoad(RoomInput *input, SchoolRoom room, EdgeLayout edgeLayout, FloorLayout floorLayout,
                   RoomOrigin origin)
{
    cylinderCount = 0;
    floorPlaneCount = 0;
    uint16_t count;
    if (edgeLayout >= CountedEdges) {
        if (roomRead(&count, sizeof count, 1, input) != 1) return false;
    } else {
        count = legacyEdgeCount(room, edgeLayout);
    }
    if (!count || count >= sizeof edges/sizeof edges[0]) return false;
    edgeCount = count;
    heightEdgeCount = edgeLayout >= HeightEdges ? count : 0;
    unsigned wordsPerEdge = heightEdgeCount ? 8 : 6;
    int scale = room == MusicRoom ? 1 : 16;
    // These streams include seams just beyond the chunk boundary.
    bool street = roomUsesSector(room);
    bool hallSeam = room == OtherworldEastHall || room == OtherworldWestHall ||
                    room == OtherworldEastLanding || room == OtherworldUpperEastHall || room == OtherworldUpperWestHall;
    int maxZ = street ? 42*4096 : room == FirstFloor || hallSeam ? 21*4096 : 20*4096;
    bool wideHall = room == NorthHall || room == OtherworldNorthHall || room == OtherworldUpperEastHall;
    int maxX = street ? 42*4096 : wideHall ? 17*4096 : 16*4096;
    for (unsigned i = 0; i < edgeCount; i++) {
        int16_t in[8] = {0};
        if (roomRead(in, sizeof in[0], wordsPerEdge, input) != wordsPerEdge) return false;
        Edge *e = &edges[i];
        *e = (Edge){in[0]*scale, in[1]*scale, in[2]*scale, in[3]*scale, in[4], in[5], in[6], in[7]};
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
    if (room == ChemistryLab || room == SplitHeadArena || room == SchoolLobby || street) {
        cylinderCount = room == ChemistryLab ? 15 : 1;
        if (street) {
            uint16_t n;
            if (roomRead(&n, sizeof n, 1, input) != 1 || n > sizeof cylinders/sizeof cylinders[0])
                return false;
            cylinderCount = n;
        }
        int maxRadius = room == SplitHeadArena || street ? 512 : 255;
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
                roomRead(streetFloor[i].cells, sizeof streetFloor[i].cells, 1, input) != 1)
                return false;
            streetFloor[i].x = floor.x;
            streetFloor[i].z = floor.z;
            for (unsigned j = 0; j < sizeof streetFloor[i].cells; j++)
                if (streetFloor[i].cells[j] != 255 && streetFloor[i].cells[j] >= floor.n)
                    return false;
        }
    }
    int floorZ = hallSeam ? 21*256 : 20*256;
    if (floorLayout != NoFloorData && !loadFloorPlanes(input, floorLayout, floorZ)) return false;
    floorPlaneRoom = room;
    // Actor collision stops at the closed leaves. The facing ray can still
    // cross the threshold, and a room transition spawns beyond the radius.
    for (unsigned i = 0; i < roomDoorCount; i++) {
        const Door *d = roomDoor(i);
        if (d->room != room) continue;
        if (edgeCount == sizeof edges/sizeof edges[0]) return false;
        int tx = d->nz, tz = -d->nx;
        int halfX = tx*d->halfWidth, halfZ = tz*d->halfWidth;
        edges[edgeCount++] = (Edge){d->x+halfX, d->z+halfZ, d->x-halfX, d->z-halfZ,
                                    tx*4096, tz*4096, 0, 0};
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

Floor collisionFloor(int x, int z)
{
    SchoolRoom room = roomCurrent();
    if (roomUsesSector(room)) {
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
            return (Floor){16*y, eq->slopeX, eq->slopeZ};
        }
        return (Floor){0};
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

void collisionMoveActor(int *worldX, int *worldZ, int dx, int dz, int floorHeight, int radius)
{
    int x = *worldX + dx, z = *worldZ + dz;
    int feet = floorHeight >> 4;
    bool body = roomCurrent() == OtherworldLockerRoom && (lockerFlags() & LockerBodyFell);
    bool gate = roomCurrent() == OtherworldBoilerRoom && !boilerGateOpened();
    bool stall = roomCurrent() == OtherworldMensRestroom && !shotgunStallOpened();
    bool raisedSpan = roomCurrent() == SchoolStreet && !drawbridgeLowered();
    // SU01FE Block perimeter. The usable side faces the boiler controls.
    static const Edge shutter = {239728, -247808, 239728, -243712, 0, -4096, -613, -613};
    // The flagged SU0001 partition edge blocks entry until the stall opens.
    static const Edge stallDoor = {75504, 243568, 75504, 247904, 0, -4096, -516, -516};
    // DEAD lies across part of the west aisle. Rotate its source offset 90 degrees.
    static const ObstacleCylinder lockerBody = {.x = -248299, .z = 84746, .radius = Radius+1351};
    // THR05FD's western barrier is active while the span is raised.
    static const Edge span = {826304, -378528, 826336, -327824, -3, -4096, -3226, -3226};
    // The largest walking step is under five centimetres. A second pass
    // resolves adjacent segments when sliding into a corner.
    for (unsigned pass = 0; pass < 2; pass++) {
        bool contact = false;
        for (unsigned i = 0; i < edgeCount; i++)
            contact |= pushFromEdge(&edges[i], &x, &z, feet, i < heightEdgeCount, radius);
        for (unsigned i = 0; i < cylinderCount; i++)
            contact |= pushFromCylinder(&cylinders[i], &x, &z, floorHeight, radius);
        if (body) contact |= pushFromCylinder(&lockerBody, &x, &z, floorHeight, radius);
        if (gate) contact |= pushFromEdge(&shutter, &x, &z, feet, true, radius);
        if (stall) contact |= pushFromEdge(&stallDoor, &x, &z, feet, true, radius);
        if (raisedSpan) contact |= pushFromEdge(&span, &x, &z, feet, true, radius);
        if (!contact) break;
    }
    *worldX = x;
    *worldZ = z;
}

void collisionMove(int *worldX, int *worldZ, int dx, int dz, int floorHeight)
{
    collisionMoveActor(worldX,worldZ,dx,dz,floorHeight,Radius);
}

static int64_t sideOf(int dx, int dz, int x, int z)
{
    return (int64_t)dx*z-(int64_t)dz*x;
}

bool collisionBlocksLine(int fromX, int fromZ, int toX, int toZ)
{
    int dx = toX-fromX, dz = toZ-fromZ;
    for (unsigned i = 0; i < edgeCount; i++) {
        const Edge *e = &edges[i];
        if ((e->ax > fromX && e->ax > toX && e->bx > fromX && e->bx > toX) ||
            (e->ax < fromX && e->ax < toX && e->bx < fromX && e->bx < toX) ||
            (e->az > fromZ && e->az > toZ && e->bz > fromZ && e->bz > toZ) ||
            (e->az < fromZ && e->az < toZ && e->bz < fromZ && e->bz < toZ)) continue;
        int64_t a = sideOf(dx, dz, e->ax-fromX, e->az-fromZ);
        int64_t b = sideOf(dx, dz, e->bx-fromX, e->bz-fromZ);
        if ((!a && !b) || (a < 0 && b < 0) || (a > 0 && b > 0)) continue;
        int64_t from = sideOf(e->bx-e->ax, e->bz-e->az, fromX-e->ax, fromZ-e->az);
        int64_t to = sideOf(e->bx-e->ax, e->bz-e->az, toX-e->ax, toZ-e->az);
        if ((from < 0 && to >= 0) || (from > 0 && to <= 0)) return true;
    }
    return false;
}
