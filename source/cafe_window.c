// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S01 MapEvent_MapItemTake, Map_WorldObjectsUpdate and AirScreamer_Control_1.
// Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "cafe.h"
#include "player.h"
#include "enemy_air.h"
#include "enemy.h"
#include "field_audio.h"
#include "audio_spatial.h"
#include "radio.h"

typedef struct { int16_t camera[7]; SceneActor hero, bird; } WindowFrame;
typedef struct { int origin[3]; WindowFrame frames[155]; int8_t motion[107][156]; } WindowTrack;
_Static_assert(sizeof(WindowFrame) == 30, "CAFE2.DMS frame");

static WindowTrack *track;
static GameState *story;
static const CameraVector radio = {9420,-2457,1121894};
static unsigned wait, flight, frame, next;
static CameraVector position;
static int birdYaw;
static bool visible;

void cafeWindowUnload(void)
{
    if (story) radioPlace(radio,0);
    story = NULL;
    if (!track) return;
    playerSetMapCamera(NULL,0);
    playerSceneMotion((ActorFrame){0},0);
    free(track);
    track = NULL;
    wait = flight = 0;
    visible = false;
}

bool cafeWindowLoad(SceneOpen open)
{
    if (track) return true;
    FILE *file = open("cafewindow");
    if (!file) return false;
    char tag[4];
    track = malloc(sizeof *track);
    bool ok = track && fread(tag,4,1,file) && !memcmp(tag,"SHCW",4) &&
              fread(track->origin,sizeof track->origin,1,file) &&
              fread(track->frames,sizeof track->frames,1,file) &&
              fread(track->motion,sizeof track->motion,1,file) && fgetc(file) == EOF && !ferror(file) &&
              !memcmp(track->origin,(int[]){883,0,69030},sizeof track->origin);
    fclose(file);
    for (unsigned i = 0; ok && i < 155; i++)
        ok = track->frames[i].camera[6] >= 128 && track->frames[i].camera[6] <= 512;
    if (!ok) cafeWindowUnload();
    return ok;
}

static CameraPose windowView(SceneKeys keys)
{
    const int16_t *a = track->frames[keys.first].camera, *b = track->frames[keys.next].camera;
    int c[6];
    for (unsigned i = 0; i < 6; i++)
        c[i] = 16*(track->origin[i%3]+cinematicLerp(a[i],b[i],keys.fraction));
    return (CameraPose){c[0],c[1],c[2],c[3],c[4],c[5]};
}

static void placeBird(SceneKeys keys)
{
    SceneActor actor = cinematicActor(track->frames[keys.first].bird,track->frames[keys.next].bird,keys.fraction);
    position = (CameraVector){16*(track->origin[0]+actor.x),16*(track->origin[1]+actor.y),
                              16*(track->origin[2]+actor.z)};
    birdYaw = actor.yaw;
    visible = true;
}

void cafeWindowTick(GameState *state)
{
    if (!track || gameEvent(state,42)) return;
    if (!gameEvent(state,41) && (state->x != 18784 || state->z != 1094800 ||
                                state->yaw != 1024 || wait > 450))
        gameSetEvent(state,41,true);
    if (gameEvent(state,41)) {
        if (flight >= 50 || abs(state->x-18784) > 2867 || abs(state->z-1094800) > 2867) {
            gameSetEvent(state,42,true);
            visible = false;
            playerSetMapCamera(NULL,0);
            return;
        }
        frame = cinematicFrame(&(SceneClip){0,448,482,2048,false},1,flight,&next);
        placeBird(cinematicKeys(&(SceneCut){0,0,25,2048,0},1,flight++));
    } else {
        frame = cinematicFrame(&(SceneClip){0,433,447,1024,true},1,wait++,&next);
        placeBird((SceneKeys){0});
    }
    CameraPose camera = windowView((SceneKeys){0});
    playerSetMapCamera(&camera,track->frames[0].camera[6]);
}

void cafeWindowDraw(unsigned fog, unsigned color)
{
    if (visible) sceneModelDraw(airScreamerModel(),position,birdYaw,frame,next,0,fog,color);
}

void cafeWindowRestore(GameState *state) { story = state; }
bool cafeExterior(void) { return story && gameEvent(story,45) && !gameEvent(story,46); }
bool cafeBroken(void) { return story && gameEvent(story,47); }

static CameraPose camera;
static int projection;
static CameraPose view(void) { return camera; }
static int lens(void) { return projection; }

static void glass(unsigned id, int z)
{
    SpatialMix mix = audioSpatialMix(&camera,(CameraVector){story->x,0,story->z},
                                     (CameraVector){3276,-7372,z},fieldAudioVolume(id),128);
    fieldAudioPlayMixed(id,mix.volume,mix.pan);
}

static void entryPose(SceneKeys keys)
{
    placeBird(keys);
    position.x += (819*sinLerp(birdYaw*8))>>12;
    position.z += (819*cosLerp(birdYaw*8))>>12;
}

enum { Turn = 432, Outside = 492, Walk = 582, Inside = 670, Break = 800, Shatter = 904, Flight = 907, End = 930 };

static bool advance(unsigned age)
{
    static const SceneCut cuts[] = {
        {0,26,37,1024,0}, {Turn,37,52,1024,0}, {Outside,53,53,0,0},
        {Walk,53,75,1024,0}, {Inside,76,154,1229,0}
    };
    static const SceneClip clips[] = {
        {0,1027,1037,1024,false}, {Turn,1038,1054,1024,false}, {Inside,948,1026,1229,false}
    };
    SceneKeys keys = cinematicKeys(cuts,sizeof cuts/sizeof *cuts,age);
    const WindowFrame *a = track->frames+keys.first, *b = track->frames+keys.next;
    camera = windowView(keys);
    projection = cinematicLerp(a->camera[6],b->camera[6],keys.fraction);
    SceneActor hero = cinematicActor(a->hero,b->hero,keys.fraction);
    story->x = 16*(track->origin[0]+hero.x);
    story->z = 16*(track->origin[2]+hero.z);
    story->yaw = hero.yaw&4095;
    playerScriptedPose(story->x,story->z,story->yaw);
    if (age == Outside) {
        gameSetEvent(story,45,true);
        radioPlace(radio,128);
    } else if (age == Inside) {
        gameSetEvent(story,46,true);
        radioPlace(radio,224);
    }
    if (cafeExterior()) {
        playerSceneMotion((ActorFrame){0},0);
        playerTick(0,0,age < Walk ? PlayerMove : PlayerScriptedWalk);
    } else {
        unsigned to;
        unsigned key = cinematicFrame(clips,sizeof clips/sizeof *clips,age,&to);
        playerSceneMotion((ActorFrame){track->motion[(key>>12)-948],track->motion[to-948],key&4095},16*hero.y);
    }
    if (age == Break) glass(CafeGlass,1096499);
    if (age == Shatter) {
        glass(CafePane,1081753);
        glass(CafeShards,1081753);
    }
    if (age >= Flight) {
        entryPose(keys);
        frame = cinematicFrame(&(SceneClip){Flight,303,314,1365,true},1,age,&next);
    }
    return true;
}

static void finishAttack(bool skipped)
{
    (void)skipped;
    // Both paths rejoin on the last CAFE2 key, including its forward offset.
    SceneActor hero = track->frames[154].hero;
    story->x = 16*(track->origin[0]+hero.x);
    story->z = 16*(track->origin[2]+hero.z);
    story->yaw = hero.yaw&4095;
    playerSceneMotion((ActorFrame){0},0);
    playerRestorePose(story);
    playerFallBackward();
    entryPose((SceneKeys){154,154,0});
    visible = false;
    enemyReleaseSlot(0,position,birdYaw);
    gameSetEvent(story,45,true);
    gameSetEvent(story,46,true);
    gameSetEvent(story,47,true);
    radioPlace(radio,224);
}

bool cafeStartAttack(SceneOpen open)
{
    static const SceneCue lines[] = {{60,150,60},{180,Turn,180}};
    static const Cinematic attack = {
        .border=BorderTrackFade, .asset="radioalert",.cues=lines,.count=2,.duration=End,.skipFrom=1,.skipUntil=End,
        .advance=advance,.view=view,.projection=lens,.finish=finishAttack
    };
    if (!story || !cafeWindowLoad(open) || !cinematicStart(&attack,open)) return false;
    playerStopMovement();
    playerSetMapCamera(NULL,0);
    visible = false;
    gameSetEvent(story,50,true);
    gameSetEvent(story,52,true);
    radioPlace(radio,224);
    return advance(0);
}

static void finishDeath(bool skipped)
{
    (void)skipped;
    gameSetEvent(story,51,true);
}

bool cafeStartDeath(SceneOpen open)
{
    static const SceneCue line = {40,294,40};
    static const Cinematic dream = {
        .asset="dream",.cues=&line,.count=1,.duration=295,.skipFrom=1,.skipUntil=295,.finish=finishDeath
    };
    if (!story || !cinematicStart(&dream,open)) return false;
    playerStopMovement();
    radioPlace(radio,0);
    gameSetEvent(story,48,true);
    gameSetEvent(story,49,false);
    gameSetEvent(story,50,false);
    gameSetEvent(story,52,false);
    return true;
}
