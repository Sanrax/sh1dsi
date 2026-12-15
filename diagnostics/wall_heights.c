// Exercise IPD wall heights independently of any converted disc assets.
#include <assert.h>
#include <math.h>
#include "collision.h"

unsigned roomDoorCount = 0;
const Door *roomDoor(unsigned index) { (void)index; return NULL; }
RoomStorage roomStorage(RoomId id) { (void)id; return RoomFlat; }
RoomId roomCurrent(void) { return SchoolCorridor; }
RoomOrigin roomOrigin(void) { return (RoomOrigin){0}; }
unsigned lockerFlags(void) { return 0; }
bool boilerGateOpened(void) { return false; }
bool shotgunStallOpened(void) { return false; }
bool drawbridgeLowered(void) { return false; }
unsigned sqrt32(unsigned value) { return sqrt(value); }

static void loadEdge(EdgeLayout layout)
{
    static const int16_t edge[] = {1, 0, 128, 0, -128, 0, 4096, -96, -32};
    const uint8_t *bytes = (const uint8_t *)edge;
    RoomInput input = {.next = bytes, .end = bytes+sizeof edge};
    assert(collisionLoad(&input, SchoolCorridor, layout, NoFloorData, (RoomOrigin){0}));
}

static bool crosses(int startY, int endY, int z)
{
    return collisionBlocksLine((CombatPoint){-1024, startY, z}, (CombatPoint){1024, endY, z});
}

static void checkFloors(void)
{
    // A landing above a lower floor, a shallow ramp and implicit ground at +X.
    const int16_t header[] = {1, -1024,128,-1024,-128,0,4096, 3};
    const int16_t lower[] = {-512,-512,512,-512,512,512,-512,512, 0,192,0,0,0};
    const int16_t ramp[] = {-512,-512,0,-512,0,512,-512,512, 0,32,0,-1024,0};
    const int16_t upper[] = {-256,-512,0,-512,0,512,-256,512, 0,-128,0,0,0};
    uint8_t buffer[sizeof header + 3*(1+sizeof lower)];
    for (int reverse = 0; reverse < 2; reverse++) {
        const int16_t *planes[] = {lower, ramp, upper};
        memcpy(buffer, header, sizeof header);
        uint8_t *p = buffer+sizeof header;
        for (int i = 0; i < 3; i++) {
            *p++ = 4;
            memcpy(p, planes[reverse ? 2-i : i], sizeof lower);
            p += sizeof lower;
        }
        RoomInput data = {.next=buffer, .end=p};
        assert(collisionLoad(&data, SchoolCorridor, CountedEdges, CountedGroundPlanes, (RoomOrigin){0}));
        assert(collisionFloor(128,0).height == 192*16);
        assert(collisionFloor(0,0).height == -128*16);
        Floor slope = collisionFloor(-384*16,0);
        assert(slope.height == 128*16 && slope.slopeX == -1024);
        int x = -384*16, z = 0;
        collisionMove(&x,&z,256,0,slope.height);
        assert(x == -368*16 && collisionFloor(x,z).height == 124*16);
        x = -128;
        collisionMove(&x,&z,256,0,-128*16);
        assert(x == -128);
        x = 128;
        collisionMoveActor(&x,&z,-256,96,192*16,512);
        assert(x == 128 && z == 96);
        x = 512*16;
        assert(collisionFloor(x+128,z).height == 0);
        collisionMove(&x,&z,128,0,192*16);
        assert(x == 512*16);
    }
}

int main(void)
{
    checkFloors();
    loadEdge(HeightEdges);
    assert(!crosses(-1536, -1536, 0));
    assert(crosses(-1024, -1024, 0));
    assert(crosses(-2048, 0, 0));
    assert(crosses(0, -2048, 0));
    assert(crosses(-1024, -1024, 1536));
    assert(!crosses(-1024, -1024, -1536));
    assert(!crosses(0, 0, 2500));

    int x = -1024, z = 0;
    collisionMoveActor(&x, &z, 900, 0, -1536, 512);
    assert(x == -124 && z == 0);
    x = -1024;
    collisionMoveActor(&x, &z, 900, 0, 0, 512);
    assert(x == -512 && z == 0);

    loadEdge(CountedEdges);
    assert(crosses(-8192, -8192, 0));
    const int16_t walls[] = {2, 32,128,32,-128,0,4096, -32,128,-32,-128,0,4096};
    RoomInput data = {.next=(void *)walls, .end=(void *)(walls+13)};
    assert(collisionLoad(&data, SchoolCorridor, CountedEdges, NoFloorData, (RoomOrigin){0}));
    CombatPoint a={-1024,0,0}, b={1024,-1024,0}, hit;
    assert(collisionWallHit(a,b,&hit) && hit.x==-512 && hit.y==-256 && !hit.z);
    assert(collisionWallHit(b,a,&hit) && hit.x==512 && hit.y==-768 && !hit.z);
    assert(!collisionWallHit(a,a,&hit));
    bool close;
    assert(collisionRunObstacle((CombatPoint){-1700,0,0},4096,0,16384,&close)==RunHighObstacle && close);
    assert(collisionRunObstacle((CombatPoint){-4300,0,0},4096,0,16384,&close)==RunHighObstacle && !close);
    assert(collisionRunObstacle((CombatPoint){-1700,0,1400},4096,0,16384,&close)==RunClear);
    assert(collisionRunObstacle((CombatPoint){-3800,0,-2300},2896,2896,16384,&close)==RunClear);
    const int16_t bench[] = {1, 0,128,0,-128,0,4096,-240,-240};
    data = (RoomInput){.next=(void *)bench, .end=(void *)(bench+9)};
    assert(collisionLoad(&data, SchoolCorridor, HeightEdges, NoFloorData, (RoomOrigin){0}));
    assert(collisionRunObstacle((CombatPoint){-1700,0,0},4096,0,16384,&close)==RunLowObstacle);
    assert(collisionRunObstacle((CombatPoint){-4900,0,0},4096,0,16384,&close)==RunClear);
    puts("Verified overlapping floors, ledges, diagonal sliding, low, sloping and heightless walls, paired run probes and glancing contacts.");
}
