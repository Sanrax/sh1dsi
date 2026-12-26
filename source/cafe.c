// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S01 MapEvent_CafeCutscene and Cybil_AnimStateUpdate.
// Copyright (C) 2026 shdecompilations.
#include <stdlib.h>
#include <string.h>
#include "cafe.h"
#include "audio_spatial.h"
#include "field_audio.h"
#include "player.h"
#include "scene_model.h"

enum { Wake = 22, Together = 222, Stand = 5178, Offer = 6981, Exchange = 8187,
       Leave = 8745, Exit = 8805, End = Exit+30, Frames = 309, MotionStart = 827 };
typedef struct { int16_t camera[7]; SceneActor harry, cybil; } Frame;
typedef struct {
    int origin[3];
    Frame frames[Frames];
    int8_t motion[258][156];
} CafeTrack;
_Static_assert(sizeof(Frame) == 30, "CAFE.DMS frame");

static const Cinematic scene;
static CafeTrack *track;
static SceneModel cybil;
static CameraPose camera;
static CameraVector position;
static int projection, cybilYaw;
static unsigned frame, next, hidden;
static RoomArrival exitPose;

#define LINE(a,b) {a,b,a}
// MAP_MESSAGES 15–58 and the waits between message groups. Page 43 is silent.
static const SceneCue lines[] = {
    LINE(62,182), LINE(222,372), LINE(372,732), LINE(732,822), LINE(822,1122),
    LINE(1122,1302), LINE(1302,1614), LINE(1614,1866), LINE(1866,2106), LINE(2106,2226),
    LINE(2226,2406), LINE(2406,2646), LINE(2646,2736), LINE(2736,2796), LINE(2796,2976),
    LINE(2976,3126), LINE(3126,3336), LINE(3336,3666), LINE(3666,3816), LINE(3816,3936),
    LINE(3936,4056), LINE(4056,4116), LINE(4116,4236), LINE(4236,4356), LINE(4356,4596),
    LINE(4596,4776), LINE(4776,5016), LINE(5016,5106), {5286,5526,0}, LINE(5526,5766),
    LINE(5766,5856), LINE(5856,6036), LINE(6036,6336), LINE(6336,6516), LINE(6606,6756),
    LINE(6756,6936), LINE(6981,7281), LINE(7281,7371), LINE(7371,7641), LINE(7641,7821),
    LINE(7857,8037), LINE(8037,8187), LINE(8187,8337), LINE(8445,8745)
};
#undef LINE

static CameraVector world(SceneActor actor)
{
    return (CameraVector){16*(track->origin[0]+actor.x),16*(track->origin[1]+actor.y),
                          16*(track->origin[2]+actor.z)};
}

static void actors(unsigned age, int height)
{
    // HARRY_M0S01_ANIM_INFOS. The first two clips hold on the sofa.
    static const SceneClip hero[] = {
        {Wake,873,900,532,false}, {Together,901,916,273,false},
        {388,1075,1080,68,true}, {Stand,1055,1074,683,false},
        {Exchange,827,872,594,false}
    };
    static const SceneClip officer[] = {
        {Together,16,21,68,true}, {388,163,173,819,false}, {443,174,180,68,true},
        {5286,109,122,683,false}, {5766,123,151,1229,false}, {5856,0,15,341,true},
        {6936,22,49,1365,true}, {Offer,80,108,205,false}, {Exchange,152,162,478,false},
        {8355,0,15,341,true}, {Leave,22,49,1365,true}
    };
    bool seated = age < Stand+120;
    if (seated || (age >= Exchange && age < Leave)) {
        unsigned to;
        unsigned key = cinematicFrame(hero,sizeof hero/sizeof *hero,age,&to);
        playerSceneMotion((ActorFrame){track->motion[(key>>12)-MotionStart],
                                      track->motion[to-MotionStart],key&4095},height);
    } else {
        playerSceneMotion((ActorFrame){0},0);
        playerTick(0,0,age < 5526 ? PlayerScriptedWalk : PlayerMove);
    }
    frame = cinematicFrame(officer,sizeof officer/sizeof *officer,age,&next);
    unsigned key = frame>>12;
    enum { Left = 16, ArmedLeft = 32, Right = 64, ArmedRight = 128 };
    hidden = key >= 91 && key < 105 ? Left|ArmedRight :
             key >= 105 && key <= 108 ? ArmedLeft|Right : ArmedLeft|ArmedRight;
}

static bool advance(unsigned age)
{
    static const SceneCut cuts[] = {
        {Wake,0,26,532,0}, {Together,27,48,273,0}, {2226,49,139,205,0}, {3936,140,140,0,0},
        {Stand,141,159,683,0}, {5286,160,173,683,0}, {5526,174,184,683,0},
        {5766,185,194,683,0}, {5856,195,195,0,0}, {6936,207,222,1365,0},
        {Offer,223,251,341,0}, {Exchange,252,280,683,0}, {8355,281,296,683,0},
        {8445,297,297,0,0}, {Leave,298,308,683,0}
    };
    SceneKeys keys = cinematicKeys(cuts,sizeof cuts/sizeof *cuts,age);
    const Frame *a = track->frames+keys.first, *b = track->frames+keys.next;
    int c[6];
    for (unsigned i = 0; i < 6; i++)
        c[i] = 16*(track->origin[i%3]+cinematicLerp(a->camera[i],b->camera[i],keys.fraction));
    camera = (CameraPose){c[0],c[1],c[2],c[3],c[4],c[5]};
    projection = cinematicLerp(a->camera[6],b->camera[6],keys.fraction);
    SceneActor hero = cinematicActor(a->harry,b->harry,keys.fraction);
    SceneActor officer = cinematicActor(a->cybil,b->cybil,keys.fraction);
    CameraVector p = world(hero);
    playerScriptedPose(p.x,p.z,hero.yaw);
    position = world(officer);
    cybilYaw = officer.yaw;
    actors(age,p.y);
    if (age == Exit) {
        SpatialMix mix = audioSpatialMix(&camera,p,(CameraVector){3276,-4915,1103872},
                                         fieldAudioVolume(CafeDoor),128);
        fieldAudioPlayMixed(CafeDoor,mix.volume,mix.pan);
    }
    return true;
}

static void release(void)
{
    playerSceneMotion((ActorFrame){0},0);
    sceneModelRelease(&cybil);
    free(track);
    track = NULL;
}

static void finish(bool skipped)
{
    (void)skipped;
    GameState pose = {.x=exitPose.x,.z=exitPose.z,.yaw=exitPose.heading};
    playerRestorePose(&pose);
}

static CameraPose view(void) { return camera; }
static int lens(void) { return projection; }
static const Cinematic scene = {
    .border = BorderTrackForce,
    .asset = "cybiltext", .cues = lines, .count = sizeof lines/sizeof *lines, .duration = End,
    .skipFrom = Wake, .skipUntil = Exit, .reveal = Wake, .advance = advance, .view = view,
    .projection = lens, .finish = finish, .release = release
};

bool cafeStart(SceneOpen open)
{
    if (cinematicActive()) return false;
    FILE *file = open("cybil");
    if (!file) return false;
    char tag[4];
    track = malloc(sizeof *track);
    bool ok = track && fread(tag,4,1,file) && !memcmp(tag,"SHCF",4) &&
              fread(track->origin,sizeof track->origin,1,file) &&
              !memcmp(track->origin,(int[]){883,0,69030},sizeof track->origin) &&
              fread(track->frames,sizeof track->frames,1,file) &&
              fread(track->motion,sizeof track->motion,1,file) &&
              sceneModelLoad(&cybil,file,"SHCY",404,240,1);
    fclose(file);
    for (unsigned i = 0; ok && i < Frames; i++)
        ok = track->frames[i].camera[6] >= 128 && track->frames[i].camera[6] <= 512;
    if (!ok || !cinematicStart(&scene,open)) {
        release();
        return false;
    }
    SceneActor hero = track->frames[Frames-1].harry;
    CameraVector p = world(hero);
    exitPose = (RoomArrival){p.x,p.z,hero.yaw&4095,CameraArrivalWarp};
    return advance(0);
}

bool cafeActive(void) { return cinematicPlaying(&scene); }

void cafeDraw(unsigned fog, unsigned color)
{
    unsigned age = cinematicAge();
    if (cafeActive() && age >= Together && age < Exit)
        sceneModelDraw(&cybil,position,cybilYaw,frame,next,hidden,fog,color);
}
