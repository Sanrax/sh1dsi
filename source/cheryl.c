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
#include "field_audio.h"
#include "player.h"
#include "vram_layout.h"

enum { Bones = 18, Skin = 16384, Palettes = 10 };
static ActorAsset actor;
static ActorTextureRegion texture;
static CameraPose camera;
static int cherylX, cherylZ, heading;
static unsigned frame, next;

void cherylUnload(void)
{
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

static void pose(unsigned age)
{
    cinematicPosition(route, sizeof route/sizeof *route, age, &cherylX, &cherylZ);
    heading = age < Run || age >= Walk ? 2816 : 2560;
    unsigned previous = frame>>12;
    frame = cinematicFrame(clips, sizeof clips/sizeof *clips, age, &next);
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

bool cherylActive(void) { return cinematicPlaying(&sighting); }

bool cherylStart(SceneOpen open)
{
    if (!actor.storage || !cinematicStart(&sighting, open)) return false;
    playerStopMovement();
    pose(0);
    track(0);
    return true;
}

void cherylDraw(unsigned fog, unsigned color)
{
    if (!actor.storage) return;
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
