// Link with diagnostics/cinematic.c, cafe.c, actor_asset.c and actor_pose.c.
// Use -DTEST_CINEMATIC -DTEST_CAFE and section GC.
#include <assert.h>
#include <nds.h>
#include "player.h"
#include "cafe.h"
#include "scene_model.h"

static unsigned draws, restored, meshes, motion, age;
unsigned GFX_TEX_FORMAT;
enum { TEXTURE_SIZE_256, TEXTURE_SIZE_128, GL_RGB16 };
void glPushMatrix(void) {}
void glTranslatef32(int x,int y,int z) { (void)x;(void)y;(void)z; }
void glRotateYi(int yaw) { (void)yaw; }
void glColor(unsigned color) { (void)color; }
void glPopMatrix(int n) { assert(n==1); }
#include "scene_model.c"

bool uploadEnemyTexture(unsigned slot, const void *data, size_t length,
                        const void *palette, size_t bytes, ActorTextureRegion *region)
{
    assert(!slot && data && length==16384 && palette && bytes==320);
    *region=(ActorTextureRegion){EnemyTextureOffset,EnemyFirstPalette};
    return true;
}
void actorSubmitMesh(const ActorPosition *p, const ActorCorner *c, const ActorBatch *b, unsigned count,
                     unsigned palette, unsigned mask, unsigned hidden)
{
    assert(p && c && b && count==27 && palette==EnemyFirstPalette && mask==15);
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
    assert(state->x==7824 && state->z==1106176 && state->yaw==2162);
    restored++;
}
bool playerTick(int turn, int walk, PlayerAction action)
{
    assert(!turn && !walk && (action==PlayerScriptedWalk || action==PlayerMove));
    return true;
}

void checkCafe(SceneOpen open)
{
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
}
