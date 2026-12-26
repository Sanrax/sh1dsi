// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEvent_CutsceneOpening. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include "opening.h"
#include "field_audio.h"
#include "audio_spatial.h"
#include "audio.h"
#include "fixed_angle.h"
#include "map_trigger.h"
#include <stdlib.h>
#include <limits.h>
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
    playerTick(0, 0, age < Look ? PlayerScriptedWalk : PlayerGesture);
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
    .border = BorderTrackForce,
    .asset = "openingtext", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = End, .skipFrom = 1, .skipUntil = End-60, .reveal = 20,
    .advance = advance, .view = view, .projection = lens, .finish = finish
};

enum { FirstPoint = 4, LastPoint = 70 };
static MapPoint points[LastPoint-FirstPoint+1];
static unsigned exclusivePoint;

static const MapPoint *point(unsigned index)
{
    return &points[index-FirstPoint];
}

static bool inside(const GameState *state, unsigned index, unsigned type)
{
    if (index < FirstPoint || index > LastPoint) return false;
    const MapPoint *p = point(index);
    return mapTriggerContains(state, p->x, p->z, type, p->a, p->b);
}

bool openingInsideEdge(const GameState *state, unsigned index)
{
    return inside(state, index, MapTriggerOriented);
}

bool openingInsideBox(const GameState *state, unsigned index)
{
    return inside(state, index, MapTriggerBox);
}

// MAP0_S00 func_800DCDA8 projects Harry onto the closest segment of
// D_800DFAE0. The third coordinate is a percentage in Q12.
typedef struct { int32_t x,z,percent; } FadePoint;
static FadePoint darkness[6];

static bool readDarkness(FILE *file)
{
    if (fread(darkness,sizeof darkness,1,file) != 1) return false;
    for (int i=0; i<6; i++) {
        const FadePoint *p = &darkness[i];
        if (p->x < -120*4096 || p->x > -80*4096 || p->z < 200*4096 || p->z > 280*4096 ||
            (i && p->percent <= p[-1].percent)) return false;
    }
    return darkness[0].percent == 0 && darkness[5].percent == 50*4096;
}

void openingAlleyTick(const GameState *state)
{
    int nearest = INT_MAX, percent = 0;
    for (int i=0; i<5; i++) {
        const FadePoint *a = &darkness[i], *b = a+1;
        int dx = (b->x-a->x)>>6, dz = (b->z-a->z)>>6;
        int x = (state->x-a->x)>>6, z = (state->z-a->z)>>6;
        int length = dx*dx+dz*dz;
        int dot = dx*x+dz*z;
        int t = dot <= 0 ? 0 : dot >= length ? 4096 : (int64_t)dot*4096/length;
        x -= dx*t>>12;
        z -= dz*t>>12;
        int distance = x*x+z*z;
        if (distance < nearest) {
            nearest = distance;
            percent = cinematicLerp(a->percent,b->percent,t);
        }
    }
    lightingTransition((EnvironmentPair){1,PresetAlleyDark},percent/100);
}

static int streetAmbience;

// MAP0_S00 events 32 and 33 run after the last frame of Harry's fall.
void openingWake(GameState *state)
{
    const MapPoint *arrival = point(4);
    gameSetEvent(state,25,true);
    gameSetEvent(state,26,true);
    state->room = Cafe;
    state->x = arrival->x;
    state->z = arrival->z;
    state->yaw = arrival->a*16;
    state->playerHealth = MaxPlayerHealth;
    state->healthSaturation = 0;
}

void openingStopAmbience(void)
{
    audioStop(streetAmbience);
    streetAmbience = 0;
}

bool openingStart(SceneOpen open)
{
    if (cinematicActive()) return false;
    FILE *file = open("opening");
    if (!file) return false;
    char magic[4];
    bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHO6", 4) &&
              fread(origin, sizeof origin, 1, file) == 1 && fread(track, sizeof track, 1, file) == 1 &&
              playerLoadGesture(file, 47, 40, 2) && readDarkness(file) &&
              fread(points, sizeof points, 1, file) == 1 &&
              point(4)->a%64 == 0 && point(5)->a%64 == 0 && point(18)->a%64 == 0 && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!ok || !cinematicStart(&opening, open)) return false;
    exclusivePoint = 0;
    streetAmbience = fieldAudioLoop(OpeningAmbience, fieldAudioVolume(OpeningAmbience));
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
    for (int i = 0; i < 3; i++)
        if (inside(state, i+7, MapTriggerBox)) return i;
    const MapPoint *edge = point(5);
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
    .border = BorderFade, .holdBorder = true,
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

// Exclusive callbacks remain suppressed until Harry leaves their trigger.
// Only point 10 sets flag 12. The gate sets flag 13 on the room transition.
unsigned openingChasePoint(GameState *state)
{
    if (exclusivePoint && !inside(state, exclusivePoint, MapTriggerOriented)) exclusivePoint = 0;
    if (!gameEvent(state, 12) && inside(state, 10, MapTriggerOriented)) {
        gameSetEvent(state, 12, true);
        return 0;
    }
    for (unsigned i = 11; i <= 14; i++) {
        if (gameEvent(state, 12) != (i == 11) || !inside(state, i, MapTriggerOriented)) continue;
        if (exclusivePoint == i) return 0;
        return exclusivePoint = i;
    }
    if (!gameEvent(state, 7))
        for (unsigned i = 15; i <= 17; i++)
            if (inside(state, i, MapTriggerBox)) return i;
    return 0;
}

enum { Warning = 18, Return = Warning+120, TurnBack = Return+30, Resume = TurnBack+12 };
static const SceneCue reminder = {Warning, Return, 0};

static bool redirectTick(unsigned age)
{
    int ageTurn = age > Return ? age-Return : 0;
    if (ageTurn > TurnBack-Return) ageTurn = TurnBack-Return;
    int angle = (heading+turnBy*ageTurn/(TurnBack-Return))&4095;
    int x, z;
    cinematicPosition(path, 2, age, &x, &z);
    playerScriptedPose(x,z,angle);
    PlayerAction action = PlayerMove;
    if (age >= TurnBack) action = PlayerScriptedRun;
    else if (age > Return) action = turnBy < 0 ? PlayerScriptedTurnLeft : PlayerScriptedTurnRight;
    playerTick(0,0,action);
    return true;
}

static void redirectEnd(bool skipped)
{
    (void)skipped;
    playerScriptedPose(path[1].x,path[1].z,(heading+turnBy)&4095);
    playerStopMovement();
}

static const Cinematic redirect = {
    .asset = "redirect", .cues = &reminder, .count = 1, .duration = Resume,
    .advance = redirectTick, .finish = redirectEnd
};

bool openingRedirect(SceneOpen open, const GameState *state, unsigned index)
{
    static const struct { int x, z, yaw; } offsets[] = {
        {0,-4096,2048}, {4096,0,1024}, {-4096,0,3072}, {2867,-2867,1536}
    };
    if (index < 11 || index > 14 || cinematicActive()) return false;
    unsigned i = index-11;
    heading = state->yaw;
    turnBy = ((offsets[i].yaw-heading+2048)&4095)-2048;
    path[0] = (SceneWaypoint){TurnBack,state->x,state->z};
    path[1] = (SceneWaypoint){Resume,state->x+offsets[i].x,state->z+offsets[i].z};
    playerStopMovement();
    return cinematicStart(&redirect, open);
}

static bool idle(unsigned age)
{
    (void)age;
    return playerTick(0,0,PlayerMove);
}

static void stop(bool skipped)
{
    (void)skipped;
    playerStopMovement();
}

bool openingGateReminder(SceneOpen open)
{
    static const SceneCue line = {1,121,0};
    static const Cinematic gate = {
        .asset = "redirect", .cues = &line, .count = 1, .duration = 121,
        .advance = idle, .finish = stop, .inspection = true
    };
    if (!cinematicStart(&gate,open)) return false;
    playerStopMovement();
    return true;
}

const Cinematic *openingInspect(const GameState *state)
{
    // MAP0_S00 events 20–22, 25–26, 28–31 and 38–69. Check only
    // on an action edge, after automatic events have had priority.
    static const struct { uint8_t first, last, required; const char *asset; } groups[] = {
        {23,25,0,NULL}, {69,70,19,"deadend"}, {28,31,0,"stretcher"},
        {36,37,0,"alleyobject"}, {38,38,24,"alleyfence"}, {39,41,0,"wheelchair"},
        {42,51,0,"alleyremains"}, {52,54,0,"wreck"}, {55,67,0,"streetblock"}
    };
    static const SceneCue line = {1,121,0};
    static Cinematic scene;
    for (unsigned i = 0; i < sizeof groups/sizeof *groups; i++) {
        if (groups[i].required && !gameEvent(state, groups[i].required)) continue;
        for (unsigned j = groups[i].first; j <= groups[i].last; j++) {
            const MapPoint *p = point(j);
            if (!(j == 69 ? openingInsideBox(state,j) : mapTriggerFacing(state,p))) continue;
            // MAP0_S00 func_800D9610 freezes movement for 0.1 s.
            scene = (Cinematic){.duration = 6, .advance = idle, .finish = stop, .inspection = true};
            if (groups[i].asset) {
                scene.asset = groups[i].asset;
                scene.cues = &line;
                scene.count = 1;
                scene.duration = line.end;
            } else {
                CameraVector source = {p->x,-4915,p->z};
                SpatialMix mix = audioSpatialMix(playerView(), (CameraVector){state->x,0,state->z},
                                                 source, fieldAudioVolume(AlleyRattle), 128);
                fieldAudioPlayMixed(AlleyRattle, mix.volume, mix.pan);
            }
            return &scene;
        }
    }
    return NULL;
}
