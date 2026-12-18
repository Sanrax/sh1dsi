// Chase from the sighting to the gate. Render code drops out with section GC.
#include <assert.h>
#include <math.h>
void glPushMatrix(void), glTranslatef32(int,int,int), glRotateYi(int), glColor(unsigned), glPopMatrix(int);
extern unsigned GFX_TEX_FORMAT;
enum { TEXTURE_SIZE_256, TEXTURE_SIZE_128, GL_RGB16 };
#include "cheryl.c"

static const Cinematic *scene;
static GameState player;
static CameraPose eye;
static unsigned gates, steps;
static int speed;

int sinLerp(int a) { return lround(4096*sin(a*6.283185307179586/32768)); }
int cosLerp(int a) { return sinLerp(a+8192); }
unsigned sqrt32(unsigned v) { return sqrt(v); }
Floor collisionFloor(int x,int z) { (void)x; (void)z; return (Floor){0}; }
void collisionMove(int *x,int *z,int dx,int dz,int floor)
{ assert(floor==0); *x+=dx; *z+=dz; }
void playerSavePose(GameState *state) { *state=player; }
const CameraPose *playerView(void) { return &eye; }
void playerSetMapCamera(const CameraPose *p,int lens) { assert(lens==(p ? 224 : 0)); if (p) eye=*p; }
int playerSpeedAlong(int direction) { return speed*cosLerp((player.yaw-direction)*8)>>12; }
void playerScriptedPose(int x,int z,int yaw) { player.x=x; player.z=z; player.yaw=yaw; }
void playerStopMovement(void) { speed=0; }
int playerRoadHeading(void) { return 0; }
void playerResumeSceneCamera(CameraPose p,int h,int dt,int rate)
{ (void)p; (void)h; (void)dt; (void)rate; assert(0); }
bool playerTick(int turn,int walk,PlayerAction action)
{
    assert(!turn && !walk && action<=PlayerScriptedTurnRight);
    return true;
}
bool cinematicStart(const Cinematic *c, SceneOpen open)
{
    assert(!open && !scene && !c->asset && !c->count);
    scene=c;
    return true;
}
bool cinematicActive(void) { return scene!=NULL; }
unsigned fieldAudioVolume(unsigned id) { return id==CherylFootstep?67:107; }
void fieldAudioPlayMixed(unsigned id,unsigned volume,unsigned pan)
{
    assert(volume && volume<=127 && pan<=127);
    if (id==CherylGate) gates++;
    else { assert(id==CherylFootstep); steps++; }
}

static void tick(void)
{
    cherylChaseTick(&player);
    assert((frame>>12)<56 && next<56);
}

int main(void)
{
    model.actor.storage=&model.actor;
    for (unsigned i=0;i<3;i++) {
        player=(GameState){.x=-29*4096,.z=125*4096,.yaw=2560};
        gameSetEvent(&player,4,true);
        cherylX=-36*4096;
        cherylZ=239*2048;
        visible=true;
        speed=5*4096;
        eye=(CameraPose){player.x,-4096,player.z+8192,cherylX,0,cherylZ};
        for (unsigned j=0;j<60;j++) tick();
        assert(gameEvent(&player,5) && !gameEvent(&player,6) && visible);
        assert(cherylX < -39*4096 && cherylZ<119*4096 && steps);
        eye.watchZ=eye.z+4096;
        eye.watchX=eye.x;
        tick();
        assert(gameEvent(&player,6) && !visible);
        int startZ=(i==0?126:i==1?116:108)*4096;
        playerScriptedPose((i==0?-56:-57)*4096,startZ,3072);
        assert(cherylEnterAlley(&player,i==2));
        assert(visible && cherylZ==startZ-(i==2?9:19)*4096);
        for (unsigned j=1;j<scene->duration;j++) {
            assert(scene->advance(j));
            eye=scene->view();
        }
        scene->finish(false);
        scene=NULL;
        assert(player.x==(i==2?-121*2048:-62*4096) && player.z==startZ-(i==2?0:40960));
        assert(player.yaw==(i==2?2560:2048));
        gameSetEvent(&player,7,true);
        gameSetEvent(&player,8,true);
        eye=(CameraPose){0,0,0,0,0,4096};  // stale street view before the next render
        tick();
        assert(visible && !gameEvent(&player,9));
        player.yaw=2048;
        speed=5*4096;
        while (player.z>47*4096) {
            player.z-=speed/60;
            tick();
        }
        for (int j=0;j<240;j++) tick();
        assert(gameEvent(&player,9) && gameEvent(&player,10) && gameEvent(&player,11));
        assert(!visible && gates==i+1);
        player.x=-58*4096;
        tick();
        assert(eye.watchX==-233103 && eye.y==-2089);
    }
    puts("Verified Cheryl's street run, three alley approaches, gate cue and close-up.");
}
