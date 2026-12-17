// Host waypoint replay. Check all three street approaches and the car trigger.
// Link audio_spatial, speed_zones and cinematic with section GC. Compile cinematic
// with TEST_CINEMATIC and rename cinematicStart and cinematicActive in that object.
#include <assert.h>
#include <math.h>
#include <string.h>
#include "opening.c"

int sinLerp(int a) { return lround(4096*sin(a*6.283185307179586/32768)); }
int cosLerp(int a) { return sinLerp(a+8192); }
static unsigned mix;
void lightingTransition(EnvironmentPair pair,unsigned value)
{
    assert(pair.off==1 && pair.on==PresetAlleyDark && value<=2048);
    mix=value;
}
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
unsigned fieldAudioVolume(unsigned id) { assert(id==CherylFootstep || id==AlleyRattle); return 67; }
void fieldAudioPlayMixed(unsigned id,unsigned volume,unsigned pan)
{
    assert((id==CherylFootstep || id==AlleyRattle) && volume && pan<=127);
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
    assert(!fseek(file,-(long)sizeof darkness,SEEK_CUR) && readDarkness(file));
    for (int i=0; i<6; i++) {
        GameState state={.x=darkness[i].x,.z=darkness[i].z};
        openingAlleyTick(&state);
        assert(mix==(unsigned)darkness[i].percent/100);
    }
    GameState midway={.x=-91*4096,.z=237*4096};
    openingAlleyTick(&midway);
    assert(mix==(unsigned)darkness[1].percent/200);
    assert(fread(points,sizeof points,1,file)==1);
    fclose(file);
    for (int i=0;i<4;i++) {
        const MapPoint *p=point(i==3?5:7+i);
        GameState state={.x=p->x,.z=p->z,.yaw=2048};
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
    for (unsigned i=10;i<=17;i++) {
        const MapPoint *p=point(i);
        GameState state={.x=p->x,.z=p->z,.yaw=0};
        gameSetEvent(&state,12,i==11);
        if (i==10) {
            assert(!openingChasePoint(&state) && gameEvent(&state,12));
            continue;
        }
        assert(openingChasePoint(&state)==i);
        if (i>=15) {
            gameSetEvent(&state,7,true);
            assert(!openingChasePoint(&state));
            continue;
        }
        assert(!openingChasePoint(&state));
        assert(openingRedirect(NULL,&state,i));
        for (unsigned tick=1;tick<scene->duration;tick++) assert(scene->advance(tick));
        scene->finish(false);
        static const int angles[]={2048,1024,3072,1536};
        assert(yaw==angles[i-11] && hypot(px-state.x,pz-state.z)>4000);
        state.x=0;
        assert(!openingChasePoint(&state));
        state.x=p->x;
        assert(openingChasePoint(&state)==i);
    }
    int count=0;
    for (unsigned i=23; i<=70; i++) {
        if ((i>=26 && i<=27) || (i>=32 && i<=35) || i==68 || i==69) continue;
        const MapPoint *p=point(i);
        GameState state={.x=p->x+sinLerp(p->a*128)/4,.z=p->z+cosLerp(p->a*128)/4,
                         .yaw=(p->a*16+2048)&4095};
        gameSetEvent(&state,19,true);
        gameSetEvent(&state,24,true);
        px=state.x; pz=state.z;
        assert(mapTriggerFacing(&state,p));
        const Cinematic *interaction=openingInspect(&state);
        assert(interaction && (i>25 ? interaction->count==1 : !interaction->asset));
        state.yaw^=2048;
        assert(!mapTriggerFacing(&state,p));
        state.x+=3*4096;
        state.z+=3*4096;
        assert(!mapTriggerFacing(&state,p));
        count++;
    }
    printf("Checked %d facing interactions at 0.25 m, facing away and out of reach.\n",count);
    puts("All four redirects, the return flag and three alley entry points passed.");
}
