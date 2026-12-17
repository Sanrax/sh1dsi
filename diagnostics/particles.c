// Build with -Idiagnostics/stubs -Isource and link room_catalog.c and -lm.
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <nds.h>
#include "room_catalog.h"

#define POLY_ID(n) ((n)<<8)
#define POLY_CULL_NONE 0
static unsigned GFX_VERTEX_RAM_USAGE, GFX_POLYGON_RAM_USAGE, GFX_TEX_FORMAT;
#define RGB15(r,g,b) ((r)|((g)<<5)|((b)<<10))
enum { TEXTURE_SIZE_32=2, TEXTURE_SIZE_128=4, TEXTURE_SIZE_256=5, GL_RGB32_A3=1 };
unsigned GFX_PAL_FORMAT;
int sinLerp(int a) { return round(4096*sin(a*3.14159265/16384)); }
int cosLerp(int a) { return sinLerp(a+8192); }
static unsigned vertices, coreRadius, streakReach;
static void glLoadIdentity(void) {}
static int depth;
static void glPushMatrix(void) { depth++; }
static void glPopMatrix(int n) { depth-=n; assert(depth>=0); }
static void glRotateXi(int angle) { (void)angle; }
static void glRotateYi(int angle) { (void)angle; }
static void glRotateZi(int angle) { (void)angle; }
static void glTranslatef32(int x,int y,int z) { (void)x; (void)y; (void)z; }
static void glColor(unsigned color) { assert(color < 32768); }
static int firstU, firstV;
#define glTexCoord2t16 recordUv
static void recordUv(int u, int v)
{
    if (!vertices) {
        firstU = u;
        firstV = v;
    }
}
#define glVertex3v16 countVertex
static void countVertex(int x, int y, int z)
{
    assert(abs(x) < 32768 && abs(y) < 32768 && abs(z) < 32768);
    if (vertices==12 && z < 0) coreRadius = abs(x)*4096/(-z);
    if (vertices>=20 && z < 0) {
        unsigned reach = sqrt((double)x*x+(double)y*y)*4096/(-z);
        if (reach>streakReach) streakReach=reach;
    }
    vertices++;
}
unsigned sqrt32(unsigned n) { return sqrt(n); }
static unsigned power;
unsigned lightingFlarePower(void) { return power; }
uint16_t lightingSnowColor(void) { return 0x7fff; }
RoomOrigin roomOrigin(void) { return (RoomOrigin){0}; }
bool arenaCleared(void) { return true; }

#include <particles.c>

static void draw(unsigned usedVertices, unsigned usedPolys, unsigned max)
{
    int clip[16] = {[0]=5734,[5]=7645,[11]=-4096,[13]=-7800};
    vertices = 0;
    GFX_VERTEX_RAM_USAGE = usedVertices;
    GFX_POLYGON_RAM_USAGE = usedPolys;
    particlesDraw(clip,731,548,1024,224,NULL,NULL,NULL);
    assert(depth==0);
    assert(vertices <= max && vertices%(activeEffects ? 4 : 3) == 0);
}

int main(void)
{
    const RoomEnvironment heavy = {.weather=2}, clear = {0}, light = {.weather=1};
    const SnowRegion *outdoors = &roomDescription(GordonYard)->snow;
    CameraPose view = {.watchZ=4096};
    particlesEnter(&clear, outdoors);
    int clip[16] = {[0]=5734,[5]=7645,[11]=-4096};
    Flashlight lamp = {.z=512, .dz=-4096};
    particlesDraw(clip,731,548,1024,224,&lamp,NULL,NULL);
    assert(!vertices);
    CombatBeam beam = {.from={-2048,0,4096}, .to={2048,0,6000}, .color=BeamGreen, .hit=true};
    particlesDraw(clip,731,548,1024,224,NULL,NULL,&beam);
    assert(vertices==11);
    vertices = 0;
    GFX_VERTEX_RAM_USAGE = 6144-384;
    particlesDraw(clip,731,548,1024,224,NULL,NULL,&beam);
    assert(!vertices);
    GFX_VERTEX_RAM_USAGE -= 4;
    particlesDraw(clip,731,548,1024,224,NULL,NULL,&beam);
    assert(vertices==4);
    GFX_VERTEX_RAM_USAGE = vertices = 0;
    beam.from = (CombatPoint){-4096,0,4096};
    beam.to = (CombatPoint){4096,0,65000};
    particlesDraw(clip,731,548,1024,224,NULL,NULL,&beam);
    assert(vertices==67);
    vertices = 0;
    beam.from.z = -4096;
    beam.to.z = -65000;
    particlesDraw(clip,731,548,1024,224,NULL,NULL,&beam);
    assert(!vertices);
    PropGlow glow = {.z=512, .radius=816, .flame=true};
    for (int quads=2; quads>=0; quads--) {
        GFX_VERTEX_RAM_USAGE = 6144-384-4*quads;
        particlesDraw(clip,731,548,1024,224,NULL,&glow,NULL);
        assert(vertices == (unsigned)quads*4);
        if (quads) assert(firstU == 96*16 && firstV == 96*16);
        vertices = 0;
    }
    GFX_VERTEX_RAM_USAGE = 0;
    glow = (PropGlow){.z=512, .radius=901};
    particlesDraw(clip,731,548,1024,224,NULL,&glow,NULL);
    assert(vertices == 8);
    vertices = 0;
    GFX_VERTEX_RAM_USAGE = 6144-384-4;
    particlesDraw(clip,731,548,1024,224,NULL,&glow,NULL);
    assert(vertices == 4);
    vertices = 0;
    GFX_VERTEX_RAM_USAGE = 6144-384-3;
    particlesDraw(clip,731,548,1024,224,NULL,&glow,NULL);
    assert(!vertices);
    GFX_VERTEX_RAM_USAGE = 0;
    glow.x = 1024;
    particlesDraw(clip,731,548,1024,224,NULL,&glow,NULL);
    assert(!vertices);
    glow.x = 0;
    glow.z = -512;
    particlesDraw(clip,731,548,1024,224,NULL,&glow,NULL);
    assert(!vertices);
    power = 256;
    particlesDraw(clip,731,548,1024,224,&lamp,NULL,NULL);
    assert(vertices > 20 && vertices <= 84);
    unsigned closeCore=coreRadius, closeReach=streakReach;
    vertices = streakReach = coreRadius = 0;
    lamp.z = 2048;
    particlesDraw(clip,731,548,1024,224,&lamp,NULL,NULL);
    assert(coreRadius && coreRadius < closeCore && streakReach < closeReach);
    lamp.z = 512;
    vertices = 0;
    lamp.dz = 4096;
    particlesDraw(clip,731,548,1024,224,&lamp,NULL,NULL);
    assert(!vertices);
    lamp.dz = -4096;
    GFX_VERTEX_RAM_USAGE = 6144-384-4*5;
    particlesDraw(clip,731,548,1024,224,&lamp,NULL,NULL);
    assert(vertices == 20);
    vertices = 0;
    GFX_VERTEX_RAM_USAGE++;
    particlesDraw(clip,731,548,1024,224,&lamp,NULL,NULL);
    assert(!vertices);
    GFX_VERTEX_RAM_USAGE = 0;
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
            Flake *p = &pool.flakes[j];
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
    particlesDrawSmoke(0,0,0);
    assert(!vertices);
    particlesStartSmoke();
    for (int i=0; i<362; i++) {
        vertices = 0;
        particlesDrawSmoke(i,0,0);
        assert(vertices<=600 && vertices%4==0);
        if (i < 180) assert(vertices>480);
        if (i > 266) assert(!vertices);
    }
    for (int i=0; i<4096; i++) {
        vertices = 0;
        particlesDrawFire(i,5670,0,0);
        assert(vertices>120 && vertices<=160 && vertices%4==0);
    }
    draw(0,2048,0);
    particlesDrawFire(0,5670,0,0);
    particlesDrawSmoke(0,0,0);
    assert(!vertices);
    particlesEnter(&heavy,outdoors);
    particlesStartSmoke();
    assert(!smokeReady);
    particlesEnter(&clear,outdoors);
    CombatPoint hit = {0,-4096,12288};
    for (unsigned i=0; i<40; i++) particlesImpact(hit);
    assert(activeEffects==31);
    particlesFlash(hit,0,true);
    particlesFlash(hit,0,false);
    assert(activeEffects==32 && combatEffects[0].kind==Flash);
    draw(0,0,148);
    assert(vertices==148);
    for (int i=0; i<25; i++) assert(particlesTick());
    assert(!activeEffects && !particlesTick());
    for (unsigned i=0; i<4; i++) {
        const BloodColor colors[] = {BloodNormal,BloodGreen,BloodViolet,BloodBlack};
        const unsigned tints[] = {RGB15(15,1,1), RGB15(2,15,2), RGB15(12,2,17), 0};
        particlesBloodColor(colors[i]);
        assert(bloodTint()==tints[i]);
        particlesBlood(hit,3);
        assert(activeEffects==3);
        draw(0,0,12);
        assert(vertices==12);
        // func_80060044 advances one of eight 32-pixel rows every 327
        // Q12 units, holding the last frame while the color fades.
        unsigned frames = 0;
        for (int t=0; t<77; t++) {
            const Effect *p = &combatEffects[1];
            if (p->life) {
                draw(0,0,12);
                unsigned row = p->age*68/327;
                if (row>7) row=7;
                assert(vertices && firstU==p->tile*512 && firstV==(int)(row*512));
                frames |= 1u<<row;
            }
            particlesTick();
        }
        assert(frames==255);
        assert(!activeEffects);
    }
    particlesFlash(hit,0,true);
    assert(activeEffects==6);
    particlesEnter(&heavy,outdoors);
    assert(!activeEffects);
    puts("Verified snow, fire, smoke, glow, blood UVs, camera cuts, lifecycle and geometry limits.");
}
