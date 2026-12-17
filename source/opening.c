// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEvent_CutsceneOpening. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include "opening.h"
#include "field_audio.h"
#include "audio_spatial.h"
#include "fixed_angle.h"
#include <stdlib.h>
#include "player.h"

enum { Look = 132, FirstLine = 162, LastKey = 852, LastLine = LastKey+90, End = LastLine+240 };
typedef struct { int16_t camera[7]; SceneActor hero; } Frame;
_Static_assert(sizeof(Frame) == 22, "opening DMS layout");
static Frame track[73];
static int origin[3], projection;
static CameraPose camera;

static const SceneCue cues[] = {
    {FirstLine, 312, 0}, {360, 450, 0}, {450, 570, 0},
    {570, 750, 0}, {LastLine, LastLine+180, 0}
};

static void pose(unsigned age)
{
    // OPEN.DMS runs at 10, 8, then 4 keys per second.
    static const SceneCut cuts[] = {
        {0, 0, 22, 683, 0}, {Look, 22, 26, 546, 0}, {FirstLine, 26, 72, 273, 0}
    };
    SceneKeys keys = cinematicKeys(cuts, sizeof cuts/sizeof *cuts, age);
    const Frame *a = track+keys.first, *b = track+keys.next;
    int c[6];
    for (unsigned i = 0; i < 6; i++)
        c[i] = 16*(origin[i%3] + cinematicLerp(a->camera[i], b->camera[i], keys.fraction));
    camera = (CameraPose){c[0],c[1],c[2],c[3],c[4],c[5]};
    projection = cinematicLerp(a->camera[6], b->camera[6], keys.fraction);
    SceneActor hero = cinematicActor(a->hero, b->hero, keys.fraction);
    playerScriptedPose(16*(origin[0]+hero.x), 16*(origin[2]+hero.z), hero.yaw);
}

static bool advance(unsigned age)
{
    if (age <= LastKey+1) pose(age);
    playerTick(0, 0, age < Look ? PlayerScriptedWalk : PlayerLookAround);
    return true;
}

static void finish(bool skipped)
{
    if (skipped) pose(End);
    playerResumeSceneCamera(camera, playerRoadHeading(), 4096/20, 4096);
}

static CameraPose view(void) { return camera; }
static int lens(void) { return projection; }

static const Cinematic opening = {
    .asset = "openingtext", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = End, .skipFrom = 1, .skipUntil = End-60, .reveal = 20,
    .advance = advance, .view = view, .projection = lens, .finish = finish
};

typedef struct { int32_t x; int16_t y; uint8_t a, b; int32_t z; } MapPoint;
_Static_assert(sizeof(MapPoint) == 12, "opening trigger layout");
static MapPoint points[4];

bool openingStart(SceneOpen open)
{
    if (cinematicActive()) return false;
    FILE *file = open("opening");
    if (!file) return false;
    char magic[4];
    bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHO2", 4) &&
              fread(origin, sizeof origin, 1, file) == 1 && fread(track, sizeof track, 1, file) == 1 &&
              playerLoadLook(file, 40, 2) && fread(points, sizeof points, 1, file) == 1 &&
              points[3].a%64 == 0 && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!ok || !cinematicStart(&opening, open)) return false;
    fieldAudioLoop(OpeningAmbience, fieldAudioVolume(OpeningAmbience));
    playerStopMovement();
    pose(0);
    return true;
}

// MAP0_S00 events 1-4 share the completion flag and three waypoint lists.
typedef struct { int8_t x, z; } HalfMetres;
static const struct {
    int heading, count;
    HalfMetres path[6]; // X and Z relative to (0,128).
} routes[] = {
    {2048, 6, {{-22,26}, {-23,18}, {-18,10}, {-21,4}, {-28,2}, {-36,3}}},
    {2560, 4, {{-12,14}, {-14,6}, {-22,0}, {-35,3}}},
    {2816, 3, {{10,2}, {-12,0}, {-35,3}}}
};

int openingFootstepRoute(const GameState *state, bool action)
{
    for (int i = 0; i < 3; i++) {
        const MapPoint *p = &points[i];
        if (abs(state->x-p->x) <= p->a*1024 && abs(state->z-p->z) <= p->b*1024) return i;
    }
    const MapPoint *edge = &points[3];
    if (action && playerFacingMapEdge(edge->x, edge->z, edge->a/64, edge->b)) return 2;
    return -1;
}

enum { Listen = 180, Turn = 30, Run = Listen+Turn+90 };
static SceneWaypoint path[7];
static int pathCount, heading, turnBy;
static const SceneCue question = {Listen+Turn, Run, 0};

static void distantStep(int x, int z)
{
    // Project the sound 16 metres toward Cheryl at (-29.5, 128.7).
    int dx = (-120832-x)>>6, dz = (527155-z)>>6;
    unsigned distance = sqrt32(dx*dx+dz*dz);
    if (distance < 16*64) return;
    CameraVector source = {x+dx*65536/(int)distance, 0, z+dz*65536/(int)distance};
    SpatialMix mix = audioSpatialMix(playerView(), (CameraVector){x,0,z}, source,
                                     fieldAudioVolume(CherylFootstep), 75+(rand()&31));
    if (mix.volume) fieldAudioPlayMixed(CherylFootstep, mix.volume, mix.pan);
}

static bool follow(unsigned age)
{
    int x, z;
    cinematicPosition(path, pathCount, age, &x, &z);
    if (age%48 == 0) distantStep(x,z);
    PlayerAction action = PlayerMove;
    if (age > Listen && age <= Listen+Turn && turnBy) {
        int turn = age-Listen;
        heading = (heading+turnBy*turn/Turn-turnBy*(turn-1)/Turn)&4095;
        action = turnBy > 0 ? PlayerScriptedTurnRight : PlayerScriptedTurnLeft;
    } else if (age >= Run) {
        int nx, nz;
        cinematicPosition(path, pathCount, age+1, &nx, &nz);
        int delta = ((fixedAngle(nx-x,nz-z)-heading+2048)&4095)-2048;
        heading = (heading+(delta < -48 ? -48 : delta > 48 ? 48 : delta))&4095;
        action = PlayerScriptedRun;
    }
    playerScriptedPose(x,z,heading);
    playerTick(0,0,action);
    return true;
}

static void arrive(bool skipped)
{
    SceneWaypoint end = path[pathCount-1];
    playerScriptedPose(end.x, end.z, 3072);
    playerStopMovement();
    (void)skipped;
}

static Cinematic footsteps = {
    .asset = "footsteps", .cues = &question, .count = 1,
    .advance = follow, .finish = arrive
};

bool openingStartFootsteps(SceneOpen open, unsigned route, const GameState *state)
{
    if (cinematicActive() || route >= sizeof routes/sizeof routes[0]) return false;
    heading = state->yaw;
    turnBy = ((routes[route].heading-heading+2048)&4095)-2048;
    path[0] = (SceneWaypoint){Run, state->x, state->z};
    pathCount = routes[route].count+1;
    for (int i = 1; i < pathCount; i++) {
        HalfMetres point = routes[route].path[i-1];
        int x = point.x*2048, z = 128*4096+point.z*2048;
        int dx = (x-path[i-1].x)>>6, dz = (z-path[i-1].z)>>6;
        int speed = mapRunSpeed(roomOverlay(roomCurrent()), x, z);
        int ticks = (sqrt32(dx*dx+dz*dz)*64*60+speed-1)/speed;
        path[i] = (SceneWaypoint){path[i-1].at+ticks, x, z};
    }
    footsteps.duration = path[pathCount-1].at;
    playerStopMovement();
    return cinematicStart(&footsteps, open);
}

unsigned openingSceneFlag(void)
{
    if (cinematicPlaying(&opening)) return 1;
    if (cinematicPlaying(&footsteps)) return 2;
    return 0;
}
