// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEvent_CutsceneCherylSpotted and Cheryl_AnimUpdate.
// Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "scene_model.h"
#include "audio_spatial.h"
#include "cheryl.h"
#include "collision.h"
#include "fixed_angle.h"
#include "field_audio.h"
#include "player_path.h"

static SceneModel model;
static CameraPose camera;
static int cherylX, cherylZ, heading;
static unsigned frame, next;
static bool visible;

void cherylUnload(void)
{
    playerSetMapCamera(NULL, 0);
    visible = false;
    sceneModelRelease(&model);
}

bool cherylLoad(SceneOpen open)
{
    FILE *file = open("cheryl");
    bool ok = file && sceneModelLoad(&model,file,"SHCH",56,0,0);
    if (file) fclose(file);
    if (!ok) cherylUnload();
    cherylX = -120832;
    cherylZ = 527155;
    heading = 2816;
    frame = next = 0;
    return ok;
}

// MapEvent_CutsceneCherylSpotted. The three movement states hold the
// dialogue clock until the respective waypoint controller returns. USA 1.1
// starts the captions on VBlanks 5529, 6183 and 6425, after the XA loads.
enum { Run = 252, Follow, Road, Call = Road+48, Walk = Call+74, Stop = Walk+26, End = Stop+110 };
static const SceneCue cues[] = {{82,Run,82}, {Call,Walk,Call}, {Stop,End,Stop}};
static const PlayerWaypoint across = {-35*4096,120*4096}, after = {-29*4096,125*4096},
                            away = {-36*4096,239*2048};
static PlayerPath girl, harry;
static CameraMotion pan;
static int elapsed, tween;
// CHERYL_ANIM_INFOS at 0x800df194. The active idle loop runs at 5 Hz.
static const SceneClip idle = {0,0,5,341,true};

static void footsteps(unsigned previous)
{
    unsigned key = frame>>12;
    if (key == previous || !(key == 42 || key == 53 || key == 16 || key == 28)) return;
    GameState hero;
    playerSavePose(&hero);
    int dx = (hero.x-cherylX)>>4, dz = (hero.z-cherylZ)>>4;
    int distance = dx*dx+dz*dz;
    if (distance >= 12000000) return;
    unsigned volume = (12000000-(distance < 4000000 ? 4000000 : distance))>>16;
    SpatialMix mix = audioSpatialMix(playerView(), (CameraVector){hero.x,0,hero.z}, (CameraVector){cherylX,0,cherylZ},
                                     fieldAudioVolume(CherylFootstep), volume);
    if (mix.volume) fieldAudioPlayMixed(CherylFootstep, mix.volume, mix.pan);
}

// Cheryl_ControlUpdate moves at moveDistance_124 only during forward
// motion. Turns clear that distance and use the walking animation.
static void moveCheryl(int dt)
{
    playerPathAdvance(&girl,cherylX,cherylZ,&heading,dt);
    int turn = girl.action == PlayerScriptedTurnLeft ? -7 :
               girl.action == PlayerScriptedTurnRight ? 7 : 0;
    heading = (heading+((turn*dt)>>4))&4095;
    bool run = girl.action == PlayerScriptedRun;
    int speed = run ? 7372 : girl.action == PlayerScriptedWalk ? 2252 : 0;
    if (speed) {
        int distance = (speed*dt)>>12;
        collisionMove(&cherylX,&cherylZ,(distance*sinLerp(8*heading))>>12,
                      (distance*cosLerp(8*heading))>>12,collisionFloor(cherylX,cherylZ).height);
    }
    // Cheryl_AnimUpdate, including the run duration cap at 1.5 m/s.
    unsigned first = run ? 34 : (speed || turn) ? 6 : 0;
    unsigned last = run ? 55 : first ? 32 : 5;
    unsigned rate = run ? 114277 : first ? (unsigned)(speed*302/10) : 5*4096;
    unsigned previous = frame>>12;
    if (previous < first || previous > last) frame = first*4096;
    else frame += (rate*dt)>>12;
    if (frame >= (last+1)*4096) frame -= (last-first+1)*4096;
    next = (frame>>12) == last ? first : (frame>>12)+1;
    if (speed) footsteps(previous);
}

static void track(int dt)
{
    // Event_TweenLinear clamps the target after five seconds. vcUserCamTarget
    // accelerates the eye toward it while the watch follows Cheryl.
    if (elapsed > 6144) {
        tween += dt;
        if (tween > 5*4096) tween = 5*4096;
    }
    int y = collisionFloor(cherylX,cherylZ).height-4096;
    CameraOverride shot = {.target={-22*4096-4*tween/5, -9830+3*tween/10,
                                    532889-4*tween/5, cherylX,y,cherylZ}};
    cameraTickScenePose(&pan,&(CameraSubject){0},&shot,0,dt);
    camera = cameraAimView(pan.eye,&pan.aim);
}

static bool advance(unsigned age)
{
    if (age == Road) playerResumeSceneCamera(camera,playerRoadHeading(),harry.rawDelta,0);
    if (age == Walk-1) playerPathStart(&girl,&away,1,2816,PlayerScriptedWalk);
    bool updated = playerPathTick(&harry);
    if (updated) {
        int dt = harry.rawDelta;
        if (age < Road) track(dt);
        if (age == Run || age == Walk) {
            elapsed += dt;
            moveCheryl(dt);
            if (!girl.count && age == Run) {
                playerScriptedPose(-26*4096,127*4096,2560);
                playerPathStart(&harry,&after,1,2560,PlayerScriptedRun);
            }
        } else if (age > Run) moveCheryl(dt);
    }
    if (((age == Run || age == Walk) && girl.count) || (age == Follow && harry.count))
        cinematicHoldClock();
    return updated || age == Road;
}

static CameraPose view(void) { return camera; }
// Step 0 temporarily positions Harry here for WorldGfx_CloseRangeChunksInit.
static const CameraVector crossing = {-40*4096,0,127*4096};
static const Cinematic sighting = {
    .streamCenter = &crossing,
    .border = BorderForce,
    .asset = "cheryltext", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = End, .reveal = 20, .advance = advance,
    .view = view, .viewUntil = Road
};

bool cherylStart(SceneOpen open)
{
    if (!model.actor.storage || !cinematicStart(&sighting, open)) return false;
    playerStopMovement();
    visible = true;
    harry = (PlayerPath){0};
    playerPathStart(&girl,&across,1,2560,PlayerScriptedRun);
    pan = (CameraMotion){0};
    elapsed = tween = 0;
    track(0);
    return true;
}

// MAP0_S00 has two different entrances into the same southbound chase.
static PlayerPath entry;
static PlayerWaypoint entryPoint;
static CameraMotion chaseMotion;
static int entryStep, entryTimer;
static bool sideEntry, gateView;
static int chaseSpeed;

static CameraPose alleyView(int x, int z, int yaw, bool entering)
{
    int c = cosLerp(8*yaw);
    int eyeX = x < -127*2048 ? -127*2048 : x > -123*2048 ? -123*2048 : x;
    int eyeZ = z+2*c+4*4096;
    if (entering && eyeZ > 130*4096) eyeZ = 130*4096;
    return (CameraPose){entering ? -62*4096 : eyeX, entering ? ((2457*c)>>12)-7536 : ((819*c)>>12)-7372,
                        eyeZ, x,-2867,z-5*4096};
}

static void followAlley(CameraPose target, int dt, bool warp)
{
    CameraOverride shot = {.target=target, .warpEye=warp, .warpWatch=warp};
    cameraTickScenePose(&chaseMotion, &(CameraSubject){0}, &shot, 0, dt);
    camera = cameraAimView(chaseMotion.eye, &chaseMotion.aim);
}

// MAP0_S00 func_800DCA30 keeps both the eye and the watch velocities
// across the handoff. Warp only when switching to or from the gate shot.
static const CameraPose *chaseCamera(int x, int z, int yaw, int dt)
{
    if (z < 48*4096 && x > -59*4096) {
        followAlley((CameraPose){-248012,-2088,195092,-233103,-5160,188989},dt,!gateView);
        gateView = true;
    } else if (z < 100*4096 || (z < 121*4096 && x < -58*4096)) {
        followAlley(alleyView(x,z,yaw,false),dt,gateView);
        gateView = false;
    } else {
        if (chaseMotion.active) playerResumeSceneCamera(camera,playerRoadHeading(),dt,0);
        chaseMotion.active = gateView = false;
        playerSetMapCamera(NULL, 0);
        return playerView();
    }
    playerSetMapCamera(&camera, 224);
    return &camera;
}

// MapEvent_CutsceneCherylIntoTheAlley. State 5 runs the path and timer
// together. State 6 keeps executing that same path after the camera cut.
static void enterFront(const GameState *hero, int dt)
{
    switch (entryStep) {
    case 1:
        if (!playerStopped() && entryTimer <= 4096) break;
        entryPoint = (PlayerWaypoint){hero->x,hero->z};
        playerPathStart(&entry,&entryPoint,1,2048,PlayerScriptedWalk);
        camera = (CameraPose){hero->x+983,-16629,hero->z-5*4096,
                              hero->x-2949,-8642,hero->z-6676};
        entryStep = 3;
        break;
    case 3:
        if (!entry.count) {
            entryTimer = 0;
            entryStep = 4;
        }
        break;
    case 4:
        if (entryTimer > 4096) {
            entryPoint = (PlayerWaypoint){-62*4096,hero->z-10*4096};
            playerPathStart(&entry,&entryPoint,1,2048,PlayerScriptedRun);
            entryTimer = 0;
            entryStep = 5;
        }
        break;
    case 5:
        if (entryTimer > 4096) entryStep = 6;
        break;
    case 6: {
        followAlley(alleyView(hero->x,hero->z,hero->yaw,true),dt,false);
        if (!entry.count) entryStep = 7;
        break;
    }
    }
}

// func_800DB26C halves g_DeltaTime only. Event_WaitTimer still counts
// g_DeltaTimeRaw for the pause before and after the turn.
static void enterSide(const GameState *hero)
{
    switch (entryStep) {
    case 1:
        if (!playerStopped() && entryTimer <= 4096) break;
        playerPathStart(&entry,&entryPoint,1,3072,PlayerScriptedRun);
        entryStep = 2;
        break;
    case 2:
        if (!entry.count) {
            entry.slow = true;
            entryTimer = 0;
            entryStep = 3;
        }
        break;
    case 3:
        if (entryTimer > 3276) {
            entryPoint = (PlayerWaypoint){hero->x,hero->z};
            playerPathStart(&entry,&entryPoint,1,2560,PlayerScriptedRun);
            entry.slow = true;
            entryStep = 4;
        }
        break;
    case 4:
        if (!entry.count) {
            entryTimer = 0;
            entryStep = 5;
        }
        break;
    case 5:
        if (entryTimer > 4096) entryStep = 6;
        break;
    }
}

static bool enterTick(unsigned age)
{
    if (!playerPathTick(&entry)) return false;
    GameState hero;
    playerSavePose(&hero);
    entryTimer += entry.rawDelta;
    if (sideEntry) {
        if (entryStep >= 4) chaseCamera(hero.x,hero.z,hero.yaw,entry.rawDelta/2);
        enterSide(&hero);
    } else enterFront(&hero,entry.rawDelta);
    frame = cinematicFrame(&idle,1,age,&next);
    return true;
}

static bool enterDone(void)
{
    return entryStep == (sideEntry ? 6 : 7);
}

static void enterFinish(bool skipped)
{
    (void)skipped;
    GameState hero;
    playerSavePose(&hero);
    chaseCamera(hero.x,hero.z,hero.yaw,4096/60);
}

static const Cinematic alley = {
    .border = BorderFade, .advance = enterTick, .complete = enterDone, .finish = enterFinish, .view = view
};

unsigned cherylSceneFlag(GameState *hero)
{
    if (cinematicPlaying(&sighting)) return 4;
    if (!cinematicPlaying(&alley)) return 0;
    if (sideEntry && entryStep >= 4) gameSetEvent(hero,8,true);
    return 7;
}

bool cherylEnterAlley(const GameState *hero, bool side)
{
    if (!model.actor.storage || cinematicActive()) return false;
    sideEntry = side;
    entry = (PlayerPath){0};
    entryPoint = (PlayerWaypoint){-121*2048,hero->z};
    entryStep = 1;
    entryTimer = 0;
    chaseMotion = (CameraMotion){0};
    gateView = false;
    camera = side ? (CameraPose){-62*4096,-9175,117*4096,-62*4096,-2867,104*4096}
                  : *playerView();
    cherylX = -62*4096;
    cherylZ = hero->z-(side ? 9 : 19)*4096;
    heading = 2048;
    chaseSpeed = 0;
    visible = true;
    return cinematicStart(&alley,NULL);
}

static bool tooFar(int x, int z, int radius)
{
    int dx = (cherylX-x)>>6, dz = (cherylZ-z)>>6;
    return dx*dx+dz*dz > (radius>>6)*(radius>>6);
}

// Horizontal extent of the original two-metre box at the field projection.
static bool outsideView(const CameraPose *eye)
{
    int vx = (eye->watchX-eye->x)>>6, vz = (eye->watchZ-eye->z)>>6;
    int dx = (cherylX-eye->x)>>6, dz = (cherylZ-eye->z)>>6;
    int side = abs(dx*vz-dz*vx), depth = dx*vx+dz*vz;
    int margin = 64*(abs(vx)+abs(vz));
    return (side-margin)*224 > (depth+margin)*160;
}

static void runTo(int x, int z, int speed)
{
    // Cheryl_Update moves before Cheryl_AnimUpdate clamps the animation speed.
    heading = fixedAngle(x-cherylX,z-cherylZ)&4095;
    int dx = (speed*sinLerp(8*heading)/60)>>12;
    int dz = (speed*cosLerp(8*heading)/60)>>12;
    collisionMove(&cherylX,&cherylZ,dx,dz,collisionFloor(cherylX,cherylZ).height);
    unsigned previous = frame>>12;
    if (previous < 34) frame = 34*4096;
    frame += speed < 6144 ? speed*31/100 : 1905;
    if (frame >= 56*4096) frame -= 22*4096;
    next = (frame>>12) == 55 ? 34 : (frame>>12)+1;
    footsteps(previous);
}

void cherylChaseTick(GameState *hero)
{
    enum { Jog = 7373 };
    // Visibility must use the new view even before the first draw after a cut.
    const CameraPose *eye = gameEvent(hero,8) ? chaseCamera(hero->x,hero->z,hero->yaw,4096/60) : playerView();
    if (gameEvent(hero,11)) return;
    bool street = !gameEvent(hero,6);
    int projected;
    if (street) {
        if (!gameEvent(hero,5)) {
            gameSetEvent(hero,5,true);
            chaseSpeed = 0;
        }
        if (tooFar(eye->x,eye->z,67584) || cherylX < -58*4096 || outsideView(eye)) {
            visible = false;
            gameSetEvent(hero,6,true);
            return;
        }
        projected = playerSpeedAlong(fixedAngle(cherylX-hero->x,cherylZ-hero->z));
        int corner = playerSpeedAlong(fixedAngle(-62*4096-hero->x,106*4096-hero->z));
        if (projected < corner) projected = corner;
    } else if (!gameEvent(hero,9)) {
        if (!gameEvent(hero,7)) return;
        if (tooFar(hero->x,hero->z+8192,59392) || cherylZ <= 49*4096 || outsideView(eye)) {
            visible = false;
            gameSetEvent(hero,9,true);
            return;
        }
        projected = playerSpeedAlong(2048);
    } else {
        if (!gameEvent(hero,10)) {
            cherylX = -61*4096;
            cherylZ = 48*4096;
            if (tooFar(hero->x,hero->z+8192,60621)) return;
            gameSetEvent(hero,10,true);
            visible = true;
            frame = 0;
        }
        runTo(-57*4096,47*4096,Jog);
        if (cherylX > -58*4096) {
            visible = false;
            gameSetEvent(hero,11,true);
            SpatialMix mix = audioSpatialMix(eye,(CameraVector){hero->x,0,hero->z},
                (CameraVector){-57*4096,-4096,47*4096},fieldAudioVolume(CherylGate),128);
            if (mix.volume) fieldAudioPlayMixed(CherylGate,mix.volume,mix.pan);
        }
        return;
    }
    if (projected > Jog) chaseSpeed = projected+(street ? 3686 : 2458);
    else if (abs(chaseSpeed-Jog) <= 34) chaseSpeed = Jog;
    else chaseSpeed += chaseSpeed < Jog ? 34 : -34;
    runTo(-62*4096,(street ? 108 : 49)*4096,chaseSpeed);
}

void cherylDraw(unsigned fog, unsigned color)
{
    if (!model.actor.storage || !visible) return;
    const CameraPose *view = playerView();
    if (abs(cherylX-view->x) > 18*4096 || abs(cherylZ-view->z) > 18*4096) return;
    CameraVector position = {cherylX,collisionFloor(cherylX,cherylZ).height,cherylZ};
    sceneModelDraw(&model,position,heading,frame,next,0,fog,color);
}
