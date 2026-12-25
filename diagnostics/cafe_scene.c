// Link with diagnostics/cinematic.c, cafe.c, cafe_window.c, field_message.c, actor_asset.c and actor_pose.c, audio_spatial.c, enemy.c, enemy_air.c and combat.c.
// Use -DTEST_CINEMATIC -DTEST_CAFE and section GC.
#include <assert.h>
#include <nds.h>
#include "player.h"
#include "cafe.h"
#include "field_message.h"
#include "field_audio.h"
#include <math.h>
#include "scene_model.h"
#include "collision.h"
#include "enemy_internal.h"

static unsigned door, glass;
unsigned sqrt32(unsigned value) { return (unsigned)sqrt(value); }
unsigned fieldAudioVolume(unsigned id) { assert(id>=CafeDoor && id<=CafeShards); return 127; }
void fieldAudioPlayMixed(unsigned id, unsigned volume, unsigned pan)
{
    if (id!=CafeDoor) {
        assert(id==CafeGlass+glass && cinematicAge()==(glass?904:800));
        glass++;
        return;
    }
    assert(id==CafeDoor && cinematicAge()==8805 && volume && volume<=127 && pan<=127);
    door++;
}

static unsigned draws, restored, meshes, motion, age;
unsigned GFX_TEX_FORMAT;
enum { TEXTURE_SIZE_256, TEXTURE_SIZE_128, GL_RGB16, GL_TEXTURE_COLOR0_TRANSPARENT };
void glPushMatrix(void) {}
void glTranslatef32(int x,int y,int z) { (void)x;(void)y;(void)z; }
void glRotateYi(int yaw) { (void)yaw; }
void glColor(unsigned color) { (void)color; }
void glPopMatrix(int n) { assert(n==1); }
#include "scene_model.c"

bool uploadEnemyTexture(unsigned slot, const void *data, size_t length,
                        const void *palette, size_t bytes, ActorTextureRegion *region)
{
    assert(slot==(length==16384) && data && palette && ((length==16384 && bytes==320) || (length==8192 && bytes==192)));
    *region=(ActorTextureRegion){EnemyTextureOffset,EnemyFirstPalette};
    return true;
}
void actorSubmitMesh(const ActorPosition *p, const ActorCorner *c, const ActorBatch *b, unsigned count,
                     unsigned palette, unsigned mask, unsigned hidden)
{
    assert(p && c && b && palette==EnemyFirstPalette && mask==15);
    if (!hidden) { assert(count==10); draws++; return; }
    assert(count==27);
    assert(hidden==144 || hidden==96 || hidden==160);
    meshes |= 1u << (hidden/16);
    draws++;
}
RoomOrigin roomOrigin(void) { return (RoomOrigin){20*4096,260*4096}; }
void playerSceneMotion(ActorFrame frame, int height)
{
    if (frame.first) {
        assert(height == 0);
        // The seated clips keep the pelvis low and back until the stand cue.
        if (age < 5178) {
            assert(frame.first[1] == 24 && frame.first[2] <= -43);
            assert(frame.next[1] == 24 && frame.next[2] <= -43);
        }
        assert(frame.next && frame.fraction>=0 && frame.fraction<4096);
        motion += 1+!frame.first[0]+!frame.next[155];
    } else assert(!frame.next);
}
void playerScriptedPose(int x, int z, int yaw)
{
    assert(x>0 && x<6*4096 && z>260*4096 && z<280*4096 && yaw>=0 && yaw<4096);
}
void playerRestorePose(const GameState *state)
{
    if (state->x==10592) { assert(state->z==1118608 && state->yaw==30); return; }
    assert(state->x==7824 && state->z==1106176 && state->yaw==2162);
    restored++;
}
bool playerTick(int turn, int walk, PlayerAction action)
{
    assert(!turn && !walk && (action==PlayerScriptedWalk || action==PlayerMove));
    return true;
}

static int lens;
void playerSetMapCamera(const CameraPose *view, int projection)
{
    if (view) assert(projection==263 && view->x==24032 && view->z==1095968);
    else assert(!projection);
    lens=projection;
}

static void checkWindow(SceneOpen open)
{
    for (int mode=0; mode<3; mode++) {
        GameState state={.x=18784,.z=1094800,.yaw=1024};
        gameSetEvent(&state,38,true);
        assert(cafeWindowLoad(open));
        draws=0;
        for (int i=0;i<(mode==0?451:3);i++) {
            cafeWindowTick(&state);
            assert(lens==263 && !gameEvent(&state,41));
            cafeWindowDraw(0,0);
        }
        assert(draws==(mode==0?451:3));
        if (mode) state.yaw--;
        for (int i=0;i<50;i++) {
            if (mode==2 && i==15) state.x-=2868;
            cafeWindowTick(&state);
            assert(gameEvent(&state,41));
            if (gameEvent(&state,42)) { assert(mode==2 && i==15); break; }
            assert(lens==263);
            cafeWindowDraw(0,0);
        }
        cafeWindowTick(&state);
        assert(gameEvent(&state,42) && !lens);
        unsigned before=draws;
        cafeWindowDraw(0,0);
        assert(before==draws);
        cafeWindowUnload();
    }
    puts("Verified Cafe map camera, delayed and immediate takeoff and distance cutoff.");
}

static int facing;
bool playerFacingPoint(int x, int z) { return x==facing && z==1121894; }
bool playerFacingMapEdge(int x, int z, unsigned axis, unsigned width)
{
    assert(z>260*4096 && z<280*4096 && axis<4 && width);
    return x==facing;
}
void playerStopMovement(void) {}

static void checkNotices(SceneOpen open)
{
    FieldInteraction response;
    GameState state={0};
    assert(fieldMessageLoad("cafenotices",open));
    const int edges[]={3276,9420,20070,14745,15974,13516,19660};
    unsigned shown=0;
    for (unsigned phase=0;phase<3;phase++) {
        gameSetEvent(&state,49,phase<2);
        gameSetEvent(&state,50,phase==1);
        gameSetEvent(&state,48,phase==2);
        for (unsigned i=0;i<sizeof edges/sizeof *edges;i++) {
            facing=edges[i];
            bool found=fieldMessageInspect(open,&state,&response);
            assert(found==!((i==1 && phase==2) || (i==2 && phase!=1)));
            if (!found) continue;
            assert(!response.error && response.handled && cinematicReading());
            for (unsigned j=1;j<=9;j++) assert(cinematicTick(true)==SceneChanged);
            cinematicDraw(3);
            assert(cinematicTick(true)==SceneFinished && !cinematicReading());
            shown++;
        }
    }
    assert(fieldMessageLoad(NULL,open) && !fieldMessageInspect(open,&state,&response));
    assert(shown==18);
    puts("Verified Cafe notices before, during and after the attack.");
}

static unsigned radioLevel, falls, kills;
static bool defeated;

int sinLerp(int angle) { return lround(4096*sin(angle*(2*3.141592653589793/32768))); }
int cosLerp(int angle) { return sinLerp(angle+8192); }
int gameDifficulty(void) { return DifficultyNormal; }
bool gameEnemyAlive(unsigned map, unsigned slot) { assert(map==Map0S01 && !slot); return !defeated; }
void gameEnemyDefeat(unsigned map, unsigned slot) { assert(gameEnemyAlive(map,slot)); defeated=true; }
void gameRecordKill(KillType type) { assert(type==ShootingKill); kills++; }
Floor collisionFloor(int x, int z) { (void)x; (void)z; return (Floor){0}; }
bool collisionBlocksLine(CombatPoint a, CombatPoint b) { (void)a; (void)b; return false; }
void collisionMoveFlying(int *x, int *z, int dx, int dz, int bottom, int radius)
{
    assert(bottom<0 && radius==2662);
    *x+=dx;
    *z+=dz;
}
void collisionMoveActor(int *x, int *z, int dx, int dz, int bottom, int radius)
{
    (void)x;(void)z;(void)dx;(void)dz;(void)bottom;(void)radius;
    assert(0);
}
bool playerLoadHitReactions(FILE *f) { return !fseek(f,4+92*156,SEEK_CUR); }
void playerFallBackward(void) { falls++; }
void radioPlace(CameraVector pos, unsigned level)
{
    assert(pos.x==9420 && pos.y==-2457 && pos.z==1121894);
    radioLevel=level;
}
const EnemySpecies *enemySpeciesForType(uint8_t type) { assert(type==2); return &airScreamerSpecies; }

static void loadBird(SceneOpen open)
{
    FILE *f=open("bird");
    assert(enemyLoad(&f,1,Map0S01));
    fclose(f);
}

static void checkAttack(SceneOpen open)
{
    for (unsigned skip=0;skip<2;skip++) {
        GameState state={0};
        gameSetEvent(&state,49,true);
        cafeWindowRestore(&state);
        assert(cafeStartAttack(open));
        assert(gameEvent(&state,50) && gameEvent(&state,52));
        assert(!cafeExterior() && !cafeBroken());
        if (!skip) for (unsigned t=1;t<930;t++) {
            assert(cinematicTick(false)==SceneChanged);
            assert(cafeExterior()==(t>=492 && t<670));
            assert(radioLevel==(cafeExterior()?128:224));
            cinematicDraw(3);
            cafeWindowDraw(0,0);
        }
        assert(cinematicTick(skip)==SceneFinished && falls==skip+1);
        assert(glass==3 && !cafeExterior() && cafeBroken() && radioLevel==224);
        int x=8298,z=1122626-3250;
        bool bitten=false;
        for (int i=0;i<230;i++) {
            CombatContact hit=enemyTick(&x,&z,0,137,true,false);
            if (hit.damage) { assert(hit.stagger && !bitten); bitten=true; }
        }
        assert(bitten);
        CombatFirearm gun={.range=12*4096,.aimAngle=1024,.aimRange=8*4096,.muzzleY=-4915,
                           .pellets=1,.pelletDamage=1000};
        CombatPoint impact;
        assert(enemyShot(&gun,x,z,0,&impact) && kills==skip+1 && !defeated);
        assert(!enemyShot(&gun,x,z,0,&impact));
        for (int i=0;i<90;i++) enemyTick(&x,&z,0,137,true,false);
        assert(defeated && cafeStartDeath(open));
        assert(!radioLevel && gameEvent(&state,48) && !gameEvent(&state,49));
        assert(!gameEvent(&state,50) && !gameEvent(&state,52));
        if (!skip) for (unsigned t=1;t<295;t++) {
            assert(cinematicTick(false)==SceneChanged);
            cinematicDraw(3);
        }
        assert(cinematicTick(skip)==SceneFinished && gameEvent(&state,51));
        cafeWindowUnload();
        enemyUnload();
        if (!skip) { defeated=false; loadBird(open); }
    }
    puts("Verified radio, glass, scripted handoff, bite, shot, death, dialogue and skip.");
}

void checkCafe(SceneOpen open)
{
    loadBird(open);
    assert(cafeStart(open) && cafeActive() && !cafeStart(open));
    for (unsigned t=1; t<8835; t++) {
        age=t;
        assert(cinematicTick(t<22 || t>=8805)==SceneChanged);
        assert(cinematicProjection()>=128 && cinematicProjection()<=512);
        cinematicDraw(3);
        cafeDraw(0,0);
    }
    assert(cinematicTick(false)==SceneFinished && !cafeActive());
    assert(restored==1 && draws==8805-222 && motion && meshes==((1<<6)|(1<<9)|(1<<10)));
    assert(cafeStart(open));
    for (unsigned i=0; i<402; i++) assert(cinematicTick(false)==SceneChanged);
    cinematicCancel();
    assert(restored==1 && !cafeActive());
    assert(cafeStart(open));
    for (unsigned i=1; i<22; i++) assert(cinematicTick(true)==SceneChanged);
    assert(cinematicTick(true)==SceneFinished && restored==2);
    assert(door==1);
    checkWindow(open);
    checkNotices(open);
    checkAttack(open);
}
