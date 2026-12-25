// Compile with -DTEST_CINEMATIC, cinematic.c, audio.c and glyph.c, run in sh1dsi/.
#include "cinematic.h"
#include <nds.h>
#include <assert.h>
#include <string.h>

static unsigned starts, playing, released, completed, skips, subtitles, fences;
static bool visible;
static int brightness;
uint16_t BG_PALETTE[256];
static uint16_t pixels[256*192/2];

void bgHide(int bg) { assert(bg==3); visible = false; }
void bgShow(int bg) { assert(bg==3); visible = true; subtitles++; }
void setBrightness(int screen, int value)
{
    assert(screen==1 && value>=-16 && value<=0);
    brightness = value;
}
uint16_t *bgGetGfxPtr(int bg) { assert(bg==3); return pixels; }
void dmaFillHalfWords(int value, void *dest, unsigned size)
{
    assert(!value && dest == pixels && size==sizeof pixels);
    memset(dest, 0, size);
}
int soundPlaySample(const void *pcm, int format, uint32_t size, uint16_t rate,
                    uint8_t volume, uint8_t pan, bool loop, uint16_t repeat)
{
    assert(pcm && format==1 && rate==37800 && volume==84 && !loop && !repeat);
    unsigned side = starts++ & 1;
    assert(size && size%4032==0 && pan==side*127 && !(playing & (1u<<side)));
    volatile uint8_t last = ((uint8_t *)pcm)[size-1];
    (void)last;
    playing |= 1u<<side;
    return side;
}
void soundKill(int ch) { assert(playing & (1u<<ch)); playing &= ~(1u<<ch); }
void soundSetPan(int ch, uint8_t value) { (void)ch; (void)value; assert(0); }
void soundSetVolume(int ch, uint8_t value) { (void)ch; (void)value; assert(0); }
uint32_t getBatteryLevel(void) { return ++fences; }

static FILE *asset(const char *name)
{
    char path[40];
    snprintf(path,sizeof path,"%s.dat",name);
    FILE *f = fopen(path,"rb");
    assert(f);
    return f;
}
static bool advance(unsigned age) { assert(cinematicAge()==age); return age&1; }
static CameraPose view(void) { return (CameraPose){.x=cinematicAge()}; }
static void release(void) { released++; }
static void finish(bool skip)
{
    assert(!cinematicActive() && !playing);
    completed++;
    skips += skip;
}

static const SceneCue courtyard[] = {{226,299,226},{664,785,664},{1315,1543,1315}};
static const SceneCue boiler[] = {{251,344,173},{437,610,465},{738,954,0},{954,1140,0},{1140,1356,0}};
static const SceneCue church[] = {
    {27,198,27},{198,576,198},{576,741,576},{744,930,744},{930,1131,930},
    {1131,1242,1131},{1242,1401,1242},{1401,1626,1401},{1629,1809,1629},{1812,1932,1812},
    {1986,2262,1986},{2262,2457,2262},{2457,2757,2457},{2757,3030,2757},{3064,3340,3064},
    {3340,3594,3340},{3594,3836,3594},{3879,4113,3879},{4116,4422,4116},{4497,4677,4497}
};

static void run(const Cinematic *scene, unsigned stop, bool cancel)
{
    starts = playing = released = completed = skips = subtitles = fences = 0;
    visible = false;
    assert(cinematicStart(scene,asset) && !cinematicStart(scene,asset));
    assert((!scene->reveal || brightness==-16) && cinematicPlaying(scene));
    unsigned voices = 0;
    for (unsigned t=1; t<=stop; t++) {
        if (t==stop && cancel) { cinematicCancel(); break; }
        bool skip = t<scene->skipFrom || t>=scene->skipUntil || (t==stop && t<scene->duration);
        SceneStep result = cinematicTick(skip);
        if (t==stop) { assert(result==SceneFinished); break; }
        assert(result==(t&1 ? SceneChanged : SceneHeld) && cinematicView().x==(int)t);
        assert(cinematicOwnsCamera()==(!scene->viewUntil || t<scene->viewUntil));
        assert(cinematicHidesPlayer()==(scene->hidePlayerFrom && t>=scene->hidePlayerFrom));
        assert(cinematicProjection()==376);
        cinematicDraw(3);
        bool line = false;
        for (unsigned i=0; i<scene->count; i++) {
            if (scene->cues[i].voice==t) voices++;
            line |= t>=scene->cues[i].begin && t<scene->cues[i].end;
        }
        assert(line==visible && starts==2*voices);
        if (t>=scene->reveal) assert(!brightness);
    }
    cinematicCancel();
    assert(!cinematicActive() && released==1 && completed==!cancel && !playing);
    assert(skips==(!cancel && stop<scene->duration) && (!voices || fences));
    if (stop==scene->duration) {
        assert(subtitles==scene->count);
        printf("%s %u ticks %u captions %u voices\n",scene->asset ? scene->asset : "silent",stop,subtitles,voices);
    }
}

// Compare the five CHRC.DMS segments against the original per-scene
// sampler, including the fractional holds before each change of shot.
static void checkChurchTrack(void)
{
    static const SceneCut cuts[] = {
        {0,0,0,0,0}, {1704,1,23,340,81636}, {3033,24,141,680,571624},
        {4116,142,165,682,0}, {4446,166,253,1023,0}
    };
    for (int t=0; t<4983; t++) {
        int frame = 0, limit = 0;
        if (t>=4446) { frame = 166*4096+(t-4446)*1023; limit = 253*4096; }
        else if (t>=4116) { frame = 142*4096+(t-4116)*682; limit = 165*4096; }
        else if (t>=3033) { frame = 24*4096+(t-3033)*680; limit = 571624; }
        else if (t>=1704) { frame = 4096+(t-1704)*340; limit = 81636; }
        if (frame>limit) frame=limit;
        unsigned a=frame>>12, b=a ? a+1 : 0;
        int fraction=frame&4095;
        if (a==23 || a==141 || a==165 || a==253) { b=a--; fraction+=4096; }
        SceneKeys keys=cinematicKeys(cuts,5,t);
        assert(keys.first==a && keys.next==b && keys.fraction==fraction);
    }
    const SceneActor a={-30,5,-5,4072}, b={20,9,-1,24};
    SceneActor mid=cinematicActor(a,b,2048);
    assert(mid.x==-5 && mid.y==7 && mid.z==-3 && mid.yaw==0);
}

int main(void)
{
    checkChurchTrack();
    Cinematic scenes[] = {
        {"courtyardintro",courtyard,3,1611,8,1543,45,advance,view,0,0,NULL,finish,release},
        {"boilerreturn",boiler,5,1485,121,1485,121,advance,view,0,0,NULL,finish,release},
        {"dahliavoices",church,20,4983,1,4983,24,advance,view,0,0,NULL,finish,release}
    };
    for (unsigned i=0; i<3; i++) {
        Cinematic *s=&scenes[i];
        run(s,s->duration,false);
        run(s,s->skipFrom,false);
        run(s,s->cues[1].begin+50,false);
        run(s,s->cues[0].voice+10,true);
        run(s,s->skipUntil-1,false);
    }
    const SceneCue lines[]={{30,216,30},{623,731,623},{853,973,853}};
    Cinematic sighting={"cheryltext",lines,3,973,0,0,20,advance,view,0,603,NULL,finish,release};
    run(&sighting,sighting.duration,false);
    run(&sighting,603,true);
    const SceneCue bodyLines[]={{144,240,144},{240,390,240}};
    Cinematic body={"corpse",bodyLines,2,390,0,0,0,advance,view,144,0,NULL,finish,release};
    run(&body,body.duration,false);
    run(&body,300,true);
    assert(!cinematicHidesPlayer());
    Cinematic silent={NULL,NULL,0,218,0,0,12,advance,view,0,0,NULL,finish,release};
    run(&silent,silent.duration,false);
    run(&silent,120,true);
    silent.count=1;
    assert(!cinematicStart(&silent,asset));
    SceneCue invalid[3]={{1,2,1},{3,4,3},{5,6,5}};
    scenes[0].cues=invalid;
    assert(!cinematicStart(scenes,asset) && !cinematicActive());
    int x,z;
    const SceneWaypoint path[]={{222,93389,595558},{240,92277,594722},{283,89019,592238}};
    cinematicPosition(path,3,214,&x,&z); assert(x==93389 && z==595558);
    cinematicPosition(path,3,231,&x,&z); assert(x==92833 && z==595140);
    cinematicPosition(path,3,299,&x,&z); assert(x==89019 && z==592238);
    const SceneClip clips[]={{0,0,15,341,true},{3033,110,175,478,false},{4446,16,44,1024,true}};
    unsigned next;
    assert(cinematicFrame(clips,3,3033,&next)==110*4096 && next==111);
    assert(cinematicFrame(clips,3,4445,&next)==175*4096 && next==175);
    assert(cinematicFrame(clips,3,4558,&next)==44*4096 && next==16);
#ifdef TEST_CAFE
    extern void checkCafe(SceneOpen open);
    unsigned oldStarts=starts, oldPages=subtitles;
    checkCafe(asset);
    assert(starts-oldStarts==2*(43+3+3) && subtitles-oldPages==44+18+3 && !playing);
    puts("Verified 8,835 Cafe ticks, 44 captions, 43 voices, both hand swaps, cancellation and skip.");
#endif
    puts("Verified fade, skip guard, camera clock, clip boundaries, release and cancellation");
}
