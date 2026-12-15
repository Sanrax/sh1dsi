// Exercise event-controlled IPD walls using locally converted rooms.
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include "collision.h"

static RoomId current;
static unsigned opened;
static RoomOrigin origin;
unsigned roomDoorCount = 0;
const Door *roomDoor(unsigned i) { (void)i; return NULL; }
RoomStorage roomStorage(RoomId id) { return id == SchoolStreet ? RoomStreamed : RoomFlat; }
RoomId roomCurrent(void) { return current; }
RoomOrigin roomOrigin(void) { return origin; }
unsigned lockerFlags(void) { return 0; }
bool boilerGateOpened(void) { return opened == 2; }
bool shotgunStallOpened(void) { return opened == 1; }
bool drawbridgeLowered(void) { return opened == 3; }
unsigned sqrt32(unsigned value) { return sqrt(value); }

static void load(const char *name, RoomId room)
{
    current = room;
    FILE *file = fopen(name, "rb");
    assert(file);
    if (room == SchoolStreet) {
        uint32_t count, offset;
        assert(!fseek(file, 4, SEEK_SET) && fread(&count, 4, 1, file) == 1 && count);
        assert(!fseek(file, 8+24*(count-1)+16, SEEK_SET) && fread(&offset, 4, 1, file) == 1);
        assert(!fseek(file, offset, SEEK_SET));
    }
    struct {
        char magic[4];
        uint16_t pages, groups;
        uint32_t textures, palettes;
        uint8_t id, flags;
        uint16_t split;
        int32_t x,z;
    } h;
    assert(fread(&h, sizeof h, 1, file) == 1 && h.id == room && (h.flags & 1));
    origin = (RoomOrigin){h.x*16,h.z*16};
    assert(!fseek(file, h.pages*12+h.textures+h.palettes, SEEK_CUR));
    RoomInput input = {.file=file};
    EdgeLayout layout = !memcmp(h.magic,"SHMF",4) ? HeightEdgesAndCylinders : HeightEdges;
    assert(collisionLoad(&input, room, layout, NoFloorData, origin));
    fclose(file);
}

static void check(unsigned controller, int x, int z, int direction, int top)
{
    CombatPoint start = {x-1300*direction,top,z}, end = {x+100*direction,top,z}, hit;
    for (opened = 0; opened < 4; opened++) {
        bool closed = opened != controller;
        assert(collisionBlocksLine(start,end) == closed);
        assert(collisionWallHit(end,start,&hit) == closed);
        if (closed) assert(abs(hit.x-x) <= 2 && hit.y == top && hit.z == z);
        int px = start.x, pz = z;
        collisionMove(&px,&pz,256*direction,0,0);
        assert(closed ? abs(px-x) >= 1226 : px == x-1044*direction);
    }
    opened = 0;
    start.y = end.y = top-16;
    assert(!collisionBlocksLine(start,end));
}

int main(void)
{
    load("otherworldboiler.dat",OtherworldBoilerRoom);
    check(2,239728,-245760,-1,-613*16);
    check(2,238736,-245760,1,-613*16);
    load("mensrestroom.dat",OtherworldMensRestroom);
    check(1,75504,245736,-1,-516*16);
    check(1,75152,245736,1,-516*16);
    load("schoolstreet.dat",SchoolStreet);
    check(3,826320,-353176,1,-3226*16);
    // Walk down the Orridge ramp, back up to the landing, and across
    // the seam between both chunks of the last streamed sector.
    int x = 792986, z = -385024;
    for (int i = 0; i < 32; i++)
        collisionMove(&x,&z,0,256,collisionFloor(x,z).height);
    assert(x == 792986 && z == -376832 && collisionFloor(x,z).height == -11232);
    for (int i = 0; i < 96; i++)
        collisionMove(&x,&z,256,0,collisionFloor(x,z).height);
    assert(x > 817000 && collisionFloor(x,z).height == -608);
    for (int i = 0; i < 96; i++)
        collisionMove(&x,&z,-256,0,collisionFloor(x,z).height);
    assert(x < 793000 && collisionFloor(x,z).height == -11232);
    x = 816128;
    z = -353176;
    for (int i = 0; i < 64; i++)
        collisionMove(&x,&z,256,0,collisionFloor(x,z).height);
    assert(x > 819200 && x <= 826320-1228 && z == -353176);
    opened = 3;
    for (int i = 0; i < 32; i++)
        collisionMove(&x,&z,256,0,collisionFloor(x,z).height);
    assert(x > 826320+1228 && z == -353176);
    // A missing cell next to y=0 used to look like ordinary ground.
    const int16_t grid[] = {1, -1024,128,-1024,-128,0,4096,-128,-128,
                            0, 1, 0,0,1, 0,0,0,0,0};
    static uint8_t bytes[sizeof grid + 160*160];
    memcpy(bytes, grid, sizeof grid);
    bytes[sizeof grid+1] = 255;
    origin = (RoomOrigin){0};
    RoomInput input = {.next=bytes, .end=bytes+sizeof bytes};
    assert(collisionLoad(&input,SchoolStreet,HeightEdgesAndCylinders,NoFloorData,origin));
    x = 960;
    z = 512;
    collisionMove(&x,&z,128,128,0);
    assert(x == 960 && z == 640);
    collisionMove(&x,&z,0,512,0);
    collisionMove(&x,&z,128,0,0);
    assert(x == 1088 && z == 1152);
    uint8_t header[] = {5,128,1,4};
    for (unsigned n = 0; n <= sizeof header; n++) {
        RoomInput input = {.next=header, .end=header+n};
        assert(!collisionLoad(&input,SchoolStreet,HeightEdges,NoFloorData,origin));
    }
    uint8_t malformed[4+2*16] = {2,128,1,1};
    const int16_t edge[] = {0,128,0,-128,0,4096,-96,-32};
    memcpy(malformed+4,edge,16);
    memcpy(malformed+20,edge,16);
    const uint8_t invalid[][2] = {{0,1}, {4,1}, {255,1}, {1,0}, {1,2}, {1,255}};
    for (unsigned i = 0; i < sizeof invalid/sizeof invalid[0]; i++) {
        memcpy(malformed+2, invalid[i], 2);
        RoomInput input = {.next=malformed, .end=malformed+sizeof malformed};
        assert(!collisionLoad(&input,SchoolCorridor,HeightEdges,NoFloorData,origin));
    }
    puts("Verified door faces, Orridge ramp, seam, span, missing floor cells and nearest hits.");
}
