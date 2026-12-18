// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S01 MapEvent_MapItemTake, Map_WorldObjectsUpdate and AirScreamer_Control_1.
// Copyright (C) 2026 shdecompilations.
#include <stdlib.h>
#include <string.h>
#include "cafe.h"
#include "player.h"
#include "scene_model.h"

typedef struct { int16_t camera[7]; SceneActor hero, bird; } WindowFrame;
typedef struct { int origin[3]; WindowFrame frames[155]; } WindowTrack;
_Static_assert(sizeof(WindowFrame) == 30, "CAFE2.DMS frame");

static WindowTrack *track;
static SceneModel bird;
static unsigned wait, flight, frame, next;
static CameraVector position;
static int birdYaw;
static bool visible;

void cafeWindowUnload(void)
{
    if (!track) return;
    playerSetMapCamera(NULL,0);
    sceneModelRelease(&bird);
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
              fread(track->frames,sizeof track->frames,1,file) && fgetc(file) == EOF && !ferror(file) &&
              !memcmp(track->origin,(int[]){883,0,69030},sizeof track->origin);
    fclose(file);
    for (unsigned i = 0; ok && i < 155; i++)
        ok = track->frames[i].camera[6] >= 128 && track->frames[i].camera[6] <= 512;
    const ActorAssetFormat format = {17,16,1,1,524,147,0,128,128,15,0};
    file = ok ? open("bird") : NULL;
    ok = file && sceneModelRead(&bird,file,"SHAS",&format,6,0,true);
    if (file) fclose(file);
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
    if (visible) sceneModelDraw(&bird,position,birdYaw,frame,next,0,fog,color);
}
