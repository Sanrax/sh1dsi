// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEvent_CutsceneCherylSpotted and Cheryl_AnimUpdate.
// Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "actor_asset.h"
#include "audio_spatial.h"
#include "cheryl.h"
#include "collision.h"
#include "fixed_angle.h"
#include "field_audio.h"
#include "player.h"
#include "vram_layout.h"

enum { Bones = 18, Skin = 16384, Palettes = 10 };
static ActorAsset actor;
static ActorTextureRegion texture;
static CameraPose camera;
static int cherylX, cherylZ, heading;
static unsigned frame, next;
static bool visible;

void cherylUnload(void)
{
    playerSetMapCamera(NULL);
    visible = false;
    actorReleaseAsset(&actor);
}

static bool load(FILE *file)
{
    static const ActorAssetFormat format = {Bones,17,1,2,56,156,255,256,128,15,0};
    struct { char magic[4]; uint16_t vertices, batches; uint32_t corners; } h;
    if (fread(&h, sizeof h, 1, file) != 1 || memcmp(h.magic,"SHCH",4) ||
        !actorReadAsset(file, &actor, &format, h.vertices, h.batches, h.corners)) return false;
    for (unsigned i = 0; i < actor.batchCount; i++)
        if (actor.batches[i].palette >= Palettes) return false;
    // The opening street has no enemies. Keep the skin in B across street
    // swaps so that scenery can continue to use the whole of bank D.
    uint16_t palettes[Palettes*16];
    uint8_t *skin = malloc(Skin);
    bool ok = skin && fread(palettes,sizeof palettes,1,file) == 1 && fread(skin,Skin,1,file) == 1 &&
              fgetc(file) == EOF && !ferror(file) &&
              uploadEnemyTexture(0,skin,Skin,palettes,sizeof palettes,&texture);
    free(skin);
    return ok;
}

bool cherylLoad(SceneOpen open)
{
    FILE *file = open("cheryl");
    bool ok = file && load(file);
    if (file) fclose(file);
    if (!ok) cherylUnload();
    cherylX = -120832;
    cherylZ = 527155;
    heading = 2816;
    frame = next = 0;
    return ok;
}

enum { Run = 216, Pan = Run+90, Follow = Run+343, Road = Follow+44,
       Call = Road+20, Walk = Call+108, Stop = Walk+122, End = Stop+120 };

static const SceneCue cues[] = {{30, Run, 30}, {Call, Walk, Call}, {Stop, End, Stop}};
static const SceneWaypoint route[] = {
    {Run,-120832,527155}, {Follow,-35*4096,120*4096}, {Walk,-35*4096,120*4096},
    {Stop,-36*4096,239*2048}
};
static const SceneClip clips[] = {
    {0,0,5,341,true}, {Run,34,55,1905,true}, {Follow,0,5,341,true},
    {Walk,6,32,1134,true}, {Stop,0,5,341,true}
};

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

static void pose(unsigned age)
{
    cinematicPosition(route, sizeof route/sizeof *route, age, &cherylX, &cherylZ);
    heading = age < Run || age >= Walk ? 2816 : 2560;
    unsigned previous = frame>>12;
    frame = cinematicFrame(clips, sizeof clips/sizeof *clips, age, &next);
    footsteps(previous);
}

static void track(unsigned age)
{
    int t = age <= Pan ? 0 : (age-Pan)*4096/300;
    camera = (CameraPose){-22*4096-4*t, -9830+3*t/2, 532889-4*t, cherylX, -4096, cherylZ};
}

static bool advance(unsigned age)
{
    pose(age);
    if (age < Road) track(age);
    PlayerAction action = PlayerMove;
    if (age >= Follow && age < Road) {
        static const SceneWaypoint harry[] = {{Follow,-26*4096,127*4096}, {Road,-29*4096,125*4096}};
        int hx, hz;
        cinematicPosition(harry, 2, age, &hx, &hz);
        playerScriptedPose(hx,hz,2560);
        action = PlayerScriptedRun;
    } else if (age == Road) {
        playerScriptedPose(-29*4096,125*4096,2560);
        playerStopMovement();
        playerResumeSceneCamera(camera, playerRoadHeading(), 4096/30, 0);
    }
    playerTick(0,0,action);
    return true;
}

static void finish(bool skipped)
{
    (void)skipped;
    pose(End);
    playerStopMovement();
}

static CameraPose view(void) { return camera; }
static const Cinematic sighting = {
    .asset = "cheryltext", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = End, .reveal = 20, .advance = advance, .finish = finish,
    .view = view, .viewUntil = Road
};

bool cherylStart(SceneOpen open)
{
    if (!actor.storage || !cinematicStart(&sighting, open)) return false;
    playerStopMovement();
    visible = true;
    pose(0);
    track(0);
    return true;
}

// MAP0_S00 has two different entrances into the same southbound chase.
static SceneWaypoint entry[2];
static int startAngle, runAngle;
static bool sideEntry;
static int chaseSpeed;

static CameraPose alleyView(int x, int z, int yaw, bool entering)
{
    int c = cosLerp(8*yaw);
    int eyeX = x < -127*2048 ? -127*2048 : x > -123*2048 ? -123*2048 : x;
    int eyeZ = z+2*c+4*4096;
    if (entering && eyeZ > 130*4096) eyeZ = 130*4096;
    return (CameraPose){entering ? -62*4096 : eyeX, entering ? 3*c/5-7536 : c/5-7373,
                        eyeZ, x,-2867,z-5*4096};
}

static const CameraPose *chaseCamera(int x, int z, int yaw)
{
    if (z < 48*4096 && x > -59*4096) {
        camera = (CameraPose){-248013,-2089,195092,-233103,-5161,188989};
    } else if (z < 100*4096 || (z < 121*4096 && x < -58*4096)) {
        camera = alleyView(x,z,yaw,false);
    } else {
        playerSetMapCamera(NULL);
        return playerView();
    }
    playerSetMapCamera(&camera);
    return &camera;
}

static bool enterTick(unsigned age)
{
    int x,z;
    int tick = age;
    cinematicPosition(entry,2,tick,&x,&z);
    int yaw = runAngle;
    PlayerAction action = tick >= entry[0].at && tick < entry[1].at ? PlayerScriptedRun : PlayerMove;
    if (!sideEntry) {
        if (age < 30) {
            int delta = ((2048-startAngle+2048)&4095)-2048;
            yaw = (startAngle+delta*tick/30)&4095;
            action = delta < 0 ? PlayerScriptedTurnLeft : PlayerScriptedTurnRight;
        } else if (tick < entry[0].at) yaw = 2048;
        if (tick >= entry[0].at+60) camera = alleyView(x,z,yaw,true);
    } else {
        int turn = tick-entry[1].at-96;
        if (turn > 0) {
            yaw = turn >= 30 ? 2560 : 3072-512*turn/30;
            if (turn < 30) action = PlayerScriptedTurnLeft;
        }
    }
    playerScriptedPose(x,z,yaw);
    playerTick(0,0,action);
    frame = cinematicFrame(clips,1,age,&next);
    return true;
}

static void enterFinish(bool skipped)
{
    (void)skipped;
    int angle = sideEntry ? 2560 : 2048;
    playerScriptedPose(entry[1].x,entry[1].z,angle);
    chaseCamera(entry[1].x,entry[1].z,angle);
    playerStopMovement();
}

static int alleyLens(void) { return 224; }
static Cinematic alley = {
    .advance = enterTick, .finish = enterFinish, .view = view, .projection = alleyLens
};

unsigned cherylSceneFlag(void)
{
    if (cinematicPlaying(&sighting)) return 4;
    if (cinematicPlaying(&alley)) return 7;
    return 0;
}

bool cherylEnterAlley(const GameState *hero, bool side)
{
    if (!actor.storage || cinematicActive()) return false;
    int x = hero->x, z = hero->z;
    startAngle = hero->yaw;
    sideEntry = side;
    entry[0] = (SceneWaypoint){side ? 0 : 90,x,z};
    entry[1] = (SceneWaypoint){0,side ? -121*2048 : -62*4096,side ? z : z-10*4096};
    int dx = (entry[1].x-x)>>6, dz = (entry[1].z-z)>>6;
    runAngle = fixedAngle(dx,dz)&4095;
    entry[1].at = entry[0].at+(sqrt32(dx*dx+dz*dz)*12+63)/64;
    alley.duration = entry[1].at+(side ? 96+30+120 : 1);
    camera = side ? (CameraPose){-62*4096,-9175,117*4096,-62*4096,-2867,104*4096}
                  : (CameraPose){x+983,-16630,z-5*4096,x-2949,-8643,z-6676};
    cherylX = -62*4096;
    cherylZ = z-(side ? 9 : 19)*4096;
    heading = 2048;
    chaseSpeed = 0;
    visible = true;
    playerStopMovement();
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
    const CameraPose *eye = gameEvent(hero,8) ? chaseCamera(hero->x,hero->z,hero->yaw) : playerView();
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
    if (!actor.storage || !visible) return;
    const CameraPose *view = playerView();
    if (abs(cherylX-view->x) > 18*4096 || abs(cherylZ-view->z) > 18*4096) return;
    ActorMatrix matrices[Bones];
    static ActorPosition positions[ActorVertexLimit];
    ActorFrame motion = {actorKeyframe(&actor,frame>>12), actorKeyframe(&actor,next), frame&4095};
    actorBuildPose(matrices, &actor.rig, motion, NULL);
    actorSkinVertices(positions, matrices, actor.vertices, actor.vertexCount);
    RoomOrigin origin = roomOrigin();
    glPushMatrix();
    glTranslatef32((cherylX-origin.x)/2, -collisionFloor(cherylX,cherylZ).height/2, (origin.z-cherylZ)/2);
    glRotateYi(-8*heading);
    GFX_TEX_FORMAT = (texture.offset>>3) | (TEXTURE_SIZE_256<<20) | (TEXTURE_SIZE_128<<23) | (GL_RGB16<<26);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    glColor(color);
    actorSubmitMesh(positions,actor.corners,actor.batches,actor.batchCount,texture.firstPalette,15,0);
    glPopMatrix(1);
}
