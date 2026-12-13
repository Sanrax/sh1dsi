// Build with -Idiagnostics/stubs -Isource and link room_catalog.c and -lm.
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <nds.h>
#include "room_catalog.h"

#define POLY_ID(n) ((n)<<8)
#define POLY_CULL_NONE 0
static unsigned GFX_VERTEX_RAM_USAGE, GFX_POLYGON_RAM_USAGE, GFX_TEX_FORMAT;
static unsigned vertices;
static void glLoadIdentity(void) {}
static void glColor(unsigned color) { assert(color); }
#define glVertex3v16 countVertex
static void countVertex(int x, int y, int z)
{
    assert(abs(x) < 32768 && abs(y) < 32768 && z >= -32768 && z < -1024);
    vertices++;
}
unsigned sqrt32(unsigned n) { return sqrt(n); }
uint16_t lightingSnowColor(void) { return 0x7fff; }
RoomOrigin roomOrigin(void) { return (RoomOrigin){0}; }
bool arenaCleared(void) { return true; }

#include "../source/particles.c"

static void draw(unsigned usedVertices, unsigned usedPolys, unsigned max)
{
    int clip[16] = {[0]=5734,[5]=7645,[11]=-4096,[13]=-7800};
    vertices = 0;
    GFX_VERTEX_RAM_USAGE = usedVertices;
    GFX_POLYGON_RAM_USAGE = usedPolys;
    particlesDraw(clip,731,548,1024,224);
    assert(vertices <= max && vertices%3 == 0);
}

int main(void)
{
    const RoomEnvironment heavy = {.weather=2}, clear = {0}, light = {.weather=1};
    const SnowRegion *outdoors = &roomDescription(GordonYard)->snow;
    CameraPose view = {.watchZ=4096};
    particlesEnter(&heavy, outdoors);
    draw(0,0,0);
    particlesCamera(&view);
    assert(snow.count==300 && snow.z==3*4096);
    draw(0,0,900);
    assert(vertices > 0);
    draw(6144,0,0);
    draw(0,2048,0);
    draw(5757,0,3);
    assert(vertices == 3);
    draw(0,1919,3);
    assert(vertices == 3);
    unsigned seed = snow.seed;
    for (int i=0; i<12000; i++) {
        assert(particlesTick()==!!(i&1));
        view.x = i%512*512;
        view.watchX = view.x;
        particlesCamera(&view);
        for (unsigned j=0; j<snow.count; j++) {
            Flake *p = &flakes[j];
            assert(abs(p->x)+abs(p->z)<=snow.radius+1024);
            assert(p->height <= snow.height && p->rest<=32 && p->speed<1024);
        }
        if (!(i%50)) draw(0,0,900);
    }
    assert(seed!=snow.seed);
    particlesEnter(&light,&roomDescription(SchoolLobby)->snow);
    assert(snow.count==150 && !snow.anchored);
    int x = 100*4096, z = 16*4096;
    reflect(&x,&z);
    assert(x==100*4096 && z==14*4096);
    particlesEnter(&heavy,&roomDescription(BridgeControl)->snow);
    x = -45*4096;
    z = 346*4096;
    reflect(&x,&z);
    assert(x < -48*4096 && z==346*4096);
    particlesEnter(&heavy,&roomDescription(BoilerRoom)->snow);
    assert(!particlesTick() && !snow.count);
    particlesEnter(&clear,outdoors);
    particlesCamera(&view);
    assert(!particlesTick() && !snow.count);
    draw(0,0,0);
    puts("Verified weather counts, camera cuts, room clipping, lifecycle and geometry limits.");
}
