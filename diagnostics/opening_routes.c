// Host waypoint replay. Check all three street approaches and the car trigger.
// Link audio_spatial, speed_zones and cinematic with section GC. Compile cinematic
// with TEST_CINEMATIC and rename cinematicStart and cinematicActive in that object.
#include <assert.h>
#include <math.h>
#include <string.h>
#include "opening.c"

static const Cinematic *scene;
static int px, pz, yaw;
static unsigned steps;
static CameraPose streetView;
const CameraPose *playerView(void)
{
    streetView=(CameraPose){px,-4096,pz+8192,px,0,pz};
    return &streetView;
}
void playerScriptedPose(int x,int z,int angle) { px=x; pz=z; yaw=angle; }
bool playerFacingMapEdge(int x,int z,unsigned axis,unsigned width)
{
    assert(x==123289 && z==630784 && axis==3 && width==12);
    return true;
}
bool playerTick(int turn,int walk,PlayerAction action)
{
    assert(!turn && !walk && action <= PlayerScriptedTurnRight);
    return true;
}
void playerStopMovement(void) {}
int playerRoadHeading(void) { return 0; }
void playerResumeSceneCamera(CameraPose p,int h,int dt,int rate)
{ (void)p; (void)h; (void)dt; (void)rate; assert(0); }
RoomId roomCurrent(void) { return OpeningStreet; }
MapOverlay roomOverlay(RoomId id) { assert(id==OpeningStreet); return Map0S00; }
unsigned sqrt32(unsigned v) { return sqrt(v); }
unsigned fieldAudioVolume(unsigned id) { assert(id==CherylFootstep); return 67; }
void fieldAudioPlayMixed(unsigned id,unsigned volume,unsigned pan)
{
    assert(id==CherylFootstep && volume && pan<=127);
    steps++;
}
bool cinematicStart(const Cinematic *c,SceneOpen open)
{
    (void)open;
    scene=c;
    return true;
}
bool cinematicActive(void) { return false; }

int main(void)
{
    FILE *file=fopen("opening.dat","rb");
    assert(file && !fseek(file,-(long)sizeof points,SEEK_END));
    assert(fread(points,sizeof points,1,file)==1);
    fclose(file);
    for (int i=0;i<4;i++) {
        GameState state={.x=points[i].x,.z=points[i].z,.yaw=2048};
        if (i==3) assert(openingFootstepRoute(&state,false)==-1);
        int route=openingFootstepRoute(&state,i==3);
        assert(route==(i==3?2:i));
        assert(openingStartFootsteps(NULL,route,&state));
        steps=0;
        px=state.x; pz=state.z;
        for (unsigned tick=1;tick<scene->duration;tick++) {
            int x=px,z=pz;
            assert(scene->advance(tick));
            assert(abs(x-px)<=344 && abs(z-pz)<=344);
        }
        scene->finish(false);
        assert(steps && yaw==3072 && px==(i?-71680:-73728) && pz==530432);
        printf("Approach %d reached the sighting at tick %u with %u steps.\n",i,scene->duration,steps);
    }
}
