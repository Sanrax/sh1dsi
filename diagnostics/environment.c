// Run from the locally converted package. The renderer records fog register writes.
#include "lighting.h"
#include "room_catalog.h"
#include <assert.h>
#include <math.h>

static unsigned clear, fogColor, shift, ramp[32];
static bool fogged, restored;

unsigned sqrt32(unsigned square) { return sqrt(square); }
int sinLerp(int a) { return round(4096*sin(a*3.14159265/16384)); }
int cosLerp(int a) { return sinLerp(a+8192); }
bool arenaCleared(void) { return restored; }
void glClearColor(unsigned r,unsigned g,unsigned b,unsigned a) { assert(a==31); clear = RGB15(r,g,b); }
void glFogColor(unsigned r,unsigned g,unsigned b,unsigned a) { assert(a==31); fogColor = RGB15(r,g,b); }
void glFogShift(unsigned n) { shift = n; }
void glFogOffset(unsigned n) { assert(!n); }
void glFogDensity(unsigned i,unsigned v) { assert(i<32 && v<=127); ramp[i] = v; }
void glEnable(unsigned n) { assert(n == GL_FOG); fogged = true; }
void glDisable(unsigned n) { assert(n == GL_FOG); fogged = false; }

uint16_t REG_BLDCNT, REG_BLDALPHA, BG_PALETTE[256];
static uint16_t mask[256*256/2];
static bool visible;
static unsigned fills;
int bgInitHidden(int layer,int type,int size,int base,int tile)
{
    assert(layer==2 && type==BgType_Bmp8 && size==BgSize_B8_256x256 && base==4 && !tile);
    return layer;
}
void bgHide(int layer) { assert(layer==2 && visible); visible=false; }
void bgShow(int layer) { assert(layer==2 && !visible); visible=true; }
void bgSetPriority(int layer,int priority) { assert(layer==0 || (layer==2 && priority==1)); }
uint16_t *bgGetGfxPtr(int layer) { assert(layer==2); return mask; }
void dmaFillHalfWords(int value,void *dest,unsigned bytes)
{
    assert(dest==mask && bytes==256*192);
    for (unsigned i=0; i<bytes/2; i++) mask[i]=value;
    fills++;
}

static void verifyBackdrop(void)
{
    lightingScreen(false);
    for (unsigned i=1; i<=2; i++) {
        lightingScreen(true);
        lightingScreen(true);
        assert(visible && REG_BLDCNT && fills==i);
        for (unsigned j=0; j<256*192/2; j++) assert(mask[j]==0xffff);
        assert(!mask[256*192/2]);
        lightingSetBrightness(i);
        assert(BG_PALETTE[255]==RGB15(i,i,i) && fills==i);
        lightingScreen(false);
        assert(!visible && !REG_BLDCNT);
        // A full-screen 16-bit overlay can reuse this memory and palette.
        mask[0]=mask[256*192/2-1]=0;
        BG_PALETTE[255]=123;
        lightingSetBrightness(3);
        assert(BG_PALETTE[255]==123);
    }
}

static void enter(RoomId id)
{
    const RoomDescription *info = roomDescription(id);
    MapOverlay map = roomOverlay(id);
    assert(lightingEnter(map, roomEnvironmentPair(info), info->lightOrigin));
}

// Compare the inverse source transform with forward-rotated, translated
// vertices. The projection table makes an exact comparison useful here.
static void verifyPropLighting(void)
{
    const Flashlight lamp = {64, -16, -96, 0, 0, 4096};
    const LitPoint vertex = {1024, -512, -2048, 64, 32, 96, 0};
    // Pivot (0,0,-1024), then translate (512,256,0), all in DS units.
    const LitPoint transformed[] = {
        {1536, 1280, -1536,  64, -96,  32, 0},
        {-512, -256, -2048, -96,  32,  64, 0},
        {1024, 1280, -2048,  32, -64,  96, 0},
        {1536, -256, -2048,  64,  32,  96, 0},
    };
    for (unsigned shift = 1; shift <= 3; shift++) {
        for (unsigned i = 0; i < 4; i++) {
            PropPose pose = {.axis=i%3,.angle=i==3 ? 0 : 8192,.pivot={0,0,-1024},.shift={512,256,0}};
            uint16_t actual, expected;
            lightingShadeProp(&vertex,&actual,1,&lamp,shift,&pose,false);
            lightingShadeProp(&transformed[i],&expected,1,&lamp,shift,&(PropPose){0},false);
            assert(actual == expected);
            if (!i) {
                // Three quarter turns in Y, X, Z order give the same basis as X alone.
                pose.axis = PropZ;
                pose.pitch = pose.yaw = 8192;
                lightingShadeProp(&vertex,&actual,1,&lamp,shift,&pose,false);
                assert(actual == expected);
            }
        }
    }
}

int main(void)
{
    verifyBackdrop();
    FILE *file = fopen("environment.dat", "rb");
    uint8_t data[1024];
    assert(file);
    size_t size = fread(data, 1, sizeof data, file);
    assert(size == 398);
    for (unsigned n=0; n<size; n++) {
        FILE *f = tmpfile();
        assert(f && fwrite(data, 1, n, f) == n);
        rewind(f);
        assert(!environmentLoad(f));
        fclose(f);
    }
    rewind(file);
    assert(environmentLoad(file));
    fclose(file);
    assert(environmentForMap(Map0S00) && !environmentForMap(MapNoOverlay));
    for (unsigned map = 0; map < MapOverlayCount; map++) {
        const RoomEnvironment *env = environmentForMap(map);
        if (!env) continue;
        assert(environmentInterior(env) == (map != MapOldTown && map != Map0S00 && map != Map0S01));
        assert(env->weather == ((map == Map0S00 || map == Map0S01 || map == MapOldTown || map == MapSchoolRestored) ? 2 : 0));
        if (map >= 3 && map <= 6) assert(env->presets.off==7 && env->presets.on==4);
    }
    for (unsigned i=0; i<roomIdLimit; i++) {
        const RoomDescription *room = roomDescription(i);
        if (!room) continue;
        restored = false;
        enter(i);
        if (room->restored) {
            restored = true;
            enter(i);
        }
    }
    restored = false;
    enter(AlleyEntrance);
    lightingReset(false);
    unsigned oldClear=65535;
    for (int i=0; i<=4096; i+=32) {
        lightingTransition((EnvironmentPair){1,PresetAlleyDark},i);
        assert(!lightingAllowsFlashlight() && !lightingEnabled());
        assert(lightingPrepare(-1,false,0) && fogged && fogColor==clear);
        assert(clear<=oldClear);
        if (!i) assert(clear==RGB15(13,12,14));
        oldClear=clear;
    }
    assert(!clear && lightingDark());
    enter(MusicRoom);
    lightingReset(true);
    assert(lightingAllowsFlashlight() && lightingBrightness());
    assert(!lightingPrepare(-1,false,0) && !fogged);
    assert(lightingFlarePower()==256);
    uint16_t colorscale[32];
    for (unsigned i=0;i<32;i++) colorscale[i]=RGB15(i,i,i);
    lightingScenePalette(colorscale,32);
    assert(!colorscale[0] && colorscale[31]==0x7fff && colorscale[8]==RGB15(15,15,15));
    for (unsigned i=1;i<32;i++) assert(colorscale[i]>=colorscale[i-1]);
    lightingPrepare(-1,false,0);
    const Flashlight lamp = {.dz = 4096};
    const LitPoint points[] = {{0,0,-2048,0,0,127,0}, {0,0,2048,0,0,-127,0}};
    uint16_t colors[2];
    lightingShade(points,colors,2,&lamp,3);
    assert(colors[0]>colors[1]);
    verifyPropLighting();
    uint16_t face = lightingActorColor(&lamp,0,0,1024,2048);
    uint16_t back = lightingActorColor(&lamp,0,0,1024,0);
    uint16_t far = lightingActorColor(&lamp,0,0,2048,2048);
    assert(face>back && face>far && face>lightingActorColor(&lamp,0,0,-1024,0));
    assert(lightingActorColor(&lamp,0,0,1000000,0)==lightingAmbientColor());
    for (int x=-16; x<=16; x++) for (int z=-16; z<=16; z++)
        for (int scale=1; scale<=64; scale*=64) for (int yaw=0; yaw<4096; yaw+=128)
            assert(lightingActorColor(&lamp, x*scale,0,z*scale,yaw)<=32767);
    for (int i=0; i<15; i++) {
        assert(lightingTick(i==0));
        assert(lightingPrepare(-1,false,0) && fogged);
        for (int k=1; k<32; k++) assert(ramp[k-1]<=ramp[k]);
    }
    assert(!lightingFlarePower());
    assert(!lightingTick(false) && !lightingEnabled() && !clear && shift==8 && ramp[9]==127);
    lightingShade(points,colors,2,&lamp,3);
    assert(colors[0]==colors[1] && colors[0]!=0);
    unsigned dark = lightingActorColor(&lamp,0,0,512,2048);
    lightingFlash();
    lightingPrepare(-1,false,0);
    assert(shift==7 && lightingActorColor(&lamp,0,0,512,2048)!=dark && lightingTick(false));
    lightingPrepare(-1,false,0);
    assert(shift==8 && lightingActorColor(&lamp,0,0,512,2048)==dark);
    restored = true;
    enter(BoilerRoom);
    lightingOverride((EnvironmentPair){19,4});
    lightingPrepare(-1,false,0);
    assert(lightingActorColor(&lamp,0,0,512,2048)!=dark);
    lightingOverride((EnvironmentPair){0});
    lightingPrepare(-1,false,0);
    assert(lightingActorColor(&lamp,0,0,512,2048)==dark);
    enter(SchoolLobby);
    assert(!lightingAllowsFlashlight() && lightingPrepare(-1,false,2));
    assert(clear==RGB15(12,11,13) && fogColor==clear);
    assert(lightingActorColor(NULL,0,0,0,0)!=lightingActorColor(NULL,0,0,0,2048));
    verifyPropLighting();
    enter(SchoolStreet);
    assert(!lightingInterior() && lightingPrepare(-1,false,0));
    assert(clear==RGB15(13,12,14) && fogColor==clear);
    enter(GordonHouse);
    lightingPrepare(-1,false,0);
    assert(clear==RGB15(11,10,12) && fogColor==clear);
    enter(BalkanChurch);
    lightingPrepare(-1,true,0);
    assert(lightingInterior() && !clear && fogColor==RGB15(13,12,14));
    enter(SplitHeadArena);
    assert(!lightingPrepare(5670,false,0));
    lightingShade(points,colors,2,&lamp,3);
    assert(lightingActorColor(NULL,0,-240,0,0)>lightingActorColor(NULL,3000,-240,0,0));
    verifyPropLighting();
    unsigned lit = colors[0];
    lightingPrepare(0,false,0);
    assert(lightingActorColor(NULL,0,-240,0,0)==lightingAmbientColor());
    lightingShade(points,colors,2,&lamp,3);
    assert(colors[0]<lit);
    puts("Verified full-screen lighting, all room environments, truncation, fog ramps, beam, flash, restored boiler, point source and all prop axes.");
}
