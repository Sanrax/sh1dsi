// SPDX-License-Identifier: GPL-3.0-only
// Groaner_Update and sharedFunc_800E71E8_2_s00 from MAP2_S00.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "audio.h"
#include "audio_spatial.h"
#include "collision.h"
#include "enemy_internal.h"
#include "field_random.h"
#include "game_state.h"
#include "groaner_control.h"
#include "player.h"
#include "particles.h"
#include "scene_model.h"

typedef struct {
    Groaner dog;
    CombatSwing bite;
    CombatPoint impulse;
    int damage;
    bool alerted;
    BloodPool blood;
} Actor;

static Actor dogs[EnemySlotLimit];
static Groaner *attacker; // charaGroupFlags[3] bit 1
static SceneModel model;
static GroanerTracks *tracks;
static GroanerSight sight[3];
static CombatMelee attack;
static AudioTone tones[6];
static uint8_t *samples;
static uint16_t footRates[256];

static void unload(void)
{
    attacker = NULL;
    if (samples) audioFree(samples);
    samples = NULL;
    free(tracks);
    tracks = NULL;
    sceneModelRelease(&model);
}

static bool load(FILE *file, const EnemyEncounterHeader *header, const EnemyEncounter *encounter, unsigned slot)
{
    const ActorAssetFormat format = {23,22,1,1,397,201,0,128,128,15,0};
    if (encounter->map != MapOldTown || header->vertices || header->batches || header->corners ||
        !header->soundBytes || header->soundBytes > 128*1024) return false;
    for (unsigned i = 0; i < encounter->count; i++)
        if (encounter->spawns[i].flags != 3 || encounter->spawns[i].scripted) return false;
    if (!playerLoadHitReactions(file)) return false;
    tracks = groanerTracksRead(file,header->shapes);
    uint16_t hit[7];
    if (!tracks || fread(sight,sizeof sight,1,file) != 1 || fread(hit,sizeof hit,1,file) != 1 ||
        fread(footRates,sizeof footRates,1,file) != 1) goto fail;
    for (unsigned i = 0; i < 3; i++)
        if (sight[i].base <= 0 || sight[i].base > 40*4096 || sight[i].step < 0 ||
            sight[i].step > 40*4096-sight[i].base) goto fail;
    for (unsigned i = 0; i < 256; i++)
        if (!footRates[i]) goto fail;
    if (hit[0] > 4096 || hit[1] >= hit[0] || !hit[2] || hit[2] > 100 ||
        hit[3] > 4096 || hit[4] > 4096 || hit[5] > 4096 || hit[6] > 4096) goto fail;
    attack = (CombatMelee){hit[1],hit[0],hit[2],222,224,{hit[3],hit[4],hit[5]},false,hit[6]};
    samples = audioReadBank(file,tones,6,header->soundBytes);
    if (samples && sceneModelRead(&model,file,"SHDG",&format,5,slot,true)) return true;
fail:
    unload();
    return false;
}

static void animate(Groaner *g, int dt)
{
    int turn = enemyAngleDelta(g->lastYaw,g->yaw);
    groanerAnimate(tracks,&g->motion,g->speed,g->scale*14745>>12,turn,g->flags & DogAlert,dt);
    g->lastYaw = g->yaw;
}

static void spawn(unsigned index, const EnemySpawn *point)
{
    dogs[index] = (Actor){0};
    Groaner *g = &dogs[index].dog;
    CombatPoint pos = {point->x,collisionFloor(point->x,point->z).height,point->z};
    groanerInit(g,pos,point->yaw,gameDifficulty(),gameEvent(&activeGame,134));
    animate(g,0);
}

static void deactivate(unsigned index)
{
    if (attacker == &dogs[index].dog) attacker = NULL;
}

static ActorCollision shapes(const Groaner *g)
{
    return actorCollisionWorld(&g->motion.shape,g->pos,g->yaw);
}

static CombatCylinder bodyShape(unsigned index)
{
    Groaner *g = &dogs[index].dog;
    return g->health < 0 ? (CombatCylinder){0} : shapes(g).body;
}

static CombatCylinder hitShape(unsigned index)
{
    Groaner *g = &dogs[index].dog;
    return g->health <= dogs[index].damage ? (CombatCylinder){0} : shapes(g).hit;
}

static void damage(unsigned index, int amount, CombatPoint source, CombatPoint impulse)
{
    (void)source;
    Actor *a = &dogs[index];
    a->damage += amount;
    a->impulse.x += impulse.x;
    a->impulse.y += impulse.y;
    a->impulse.z += impulse.z;
}

static CameraVector position(const Groaner *g)
{
    return (CameraVector){g->pos.x,g->pos.y,g->pos.z};
}

static EnemyLocation location(unsigned index)
{
    Actor *a = &dogs[index];
    Groaner *g = &a->dog;
    return (EnemyLocation){.position=position(g),.watchY=g->pos.y+g->motion.shape.aimY,
        .alive=g->health>a->damage,.yaw=g->yaw,.finishRadius=(g->flags & DogProne) ? 3481 : 0,
        .unaware=!a->alerted,.corpse=g->health<0};
}

// Chara_MovementUpdate1. Apply the extra stun displacement independently of speed.
static void move(unsigned index, GroanerStep step, int dt)
{
    Groaner *g = &dogs[index].dog;
    int distance = dt*g->speed>>12;
    int dx = (distance*sinLerp(g->heading*8)>>12)+step.x;
    int dz = (distance*cosLerp(g->heading*8)>>12)+step.z;
    CombatCylinder c = bodyShape(index);
    int x = c.x, z = c.z;
    if (c.radius) enemyMoveBody(&groanerSpecies,index,&c,dx,dz);
    g->pos.x += c.x-x;
    g->pos.z += c.z-z;
    g->pos.y += (int64_t)dt*g->fall>>12;
    int floor = collisionFloor(g->pos.x,g->pos.z).height;
    if (g->pos.y > floor) {
        g->pos.y = floor;
        g->fall = 0;
    }
    if (g->pos.y == floor) g->flags &= ~DogAirborne;
    else g->flags |= DogAirborne;
}

static CombatContact tick(const EnemyEncounter *encounter, unsigned index, const EnemyPlayer *player, bool grabbed)
{
    Actor *a = &dogs[index];
    Groaner *g = &a->dog;
    int dt = player->dt, before = g->state;
    CombatContact hit = {0};
    if (!dt) return hit;
    int x = *player->x, z = *player->z;
    GroanerTarget p = {.pos={x,collisionFloor(x,z).height,z},.yaw=player->yaw,.self=index,
        .dt=dt,.gravity=dt*98/10,.noise=playerNoise(),.available=player->targetable && !grabbed && !attacker};
    if (a->damage) {
        bool prone = g->flags & DogProne;
        groanerHurt(g,&p,a->damage,a->impulse);
        a->damage = 0;
        a->impulse = (CombatPoint){0};
        // Savegame_EnemyStateUpdate occurs on knockdown, even before the finishing blow.
        if (!prone && (g->flags & DogProne)) enemyRecordDefeat(encounter,index);
    }
    GroanerStep step = groanerControl(g,&p,sight);
    // MAP2_S00 GroanerFlag_6 latches the request even if every
    // candidate failed the floor check. The status selects a scatter row.
    if (g->state == DogDeath && !(g->flags & (DogAirborne | DogBlood)) && !g->speed) {
        unsigned clip = g->motion.anim.status/2;
        unsigned status = clip == DogDeadFront ? 2*DogRecoilFront+1 :
                          clip == DogDeadRight ? 2*DogFallForward :
                          clip == DogDeadLeft ? 2*DogFallForward+1 : 0;
        if (status) {
            bloodStart(&a->blood,status,g->pos,g->yaw);
            g->flags |= DogBlood;
        }
    }
    if (a->blood.count) particlesPoolTick(&a->blood,dt);
    if (g->state == DogAttack) attacker = g;
    else deactivate(index);
    if (step.bite && player->targetable && !grabbed) {
        CombatCylinder body = shapes(g).body;
        CombatAim aim = {{body.x,g->pos.y-3276,body.z},g->yaw,1024};
        CombatCylinder target = {x,z,p.pos.y-6553,p.pos.y,942};
        hit = combatMelee(&attack,&a->bite,g->motion.anim.time,aim,&target,collisionBlocksLine,&enemyRandomState);
    }
    if (g->motion.anim.status != 2*DogLeap+1) a->bite = (CombatSwing){0};
    move(index,step,dt);
    if (g->health > 0) enemySeparatePlayer(player,bodyShape(index));
    animate(g,dt);
    if (g->state != before) g->flags &= ~DogStarted;
    if (g->flags & DogDetected) a->alerted = true;
    return hit;
}

static void sound(const Groaner *g, unsigned effect, unsigned level, int pitch,
                  CameraVector listener, const CameraPose *view)
{
    AudioTone tone = tones[effect];
    SpatialMix mix = audioSpatialMix(view,listener,position(g),tone.volume,level);
    if (!mix.volume) return;
    unsigned rate = effect == 4 ? footRates[(uint8_t)pitch] : tone.rate;
    audioPlayOwned(samples,samples+tone.offset,tone.bytes,rate,mix.volume,mix.pan,false,0);
}

static int randomBelow(int limit)
{
    return (fieldRandomNext(&enemyRandomState)>>17)%limit;
}

static void soundTick(unsigned index, int x, int z, const CameraPose *view, int dt)
{
    Groaner *g = &dogs[index].dog;
    CameraVector listener = {x,collisionFloor(x,z).height,z};
    if (g->voiceTimer > 0) {
        g->voiceTimer -= dt;
        if (g->voiceTimer <= 0) g->voiceTimer = g->voice = 0;
    } else if (g->voiceTimer < 0) {
        g->voiceTimer += dt;
        if (g->voiceTimer >= 0) {
            sound(g,3,128,0,listener,view);
            g->voiceTimer = 8192;
        }
    }
    unsigned clip = g->motion.anim.status/2;
    if (g->voice != 4 && g->request == 4) {
        g->voiceTimer = 4096;
        g->voice = 4;
        bool ground = g->health > 0 && (g->flags & DogProne) && !(g->flags & DogFell);
        sound(g,ground ? 1 : 5,128,0,listener,view);
        g->flags &= ~DogFell;
    } else if (g->voice != 4 && g->voice != 2 && g->request == 2) {
        g->voiceTimer = -1228;
        g->voice = 2;
    } else if (!g->voice && !g->request && g->health > 0) {
        if (g->motion.anim.status == 2*DogRun+1) {
            sound(g,2,64,0,listener,view);
            g->voiceTimer = 2048+randomBelow(409);
            g->voice = 3;
        } else if (clip != DogLeap && clip != DogWindup && !randomBelow(16)) {
            sound(g,0,(g->health/280>>7)+32,0,listener,view);
            g->voiceTimer = 19660+randomBelow(13107);
            g->voice = 1;
        }
    }
    g->request = 0;
    int frame = g->motion.anim.time>>12;
    int feet = ((frame > 365 && frame < 370) || (frame > 374 && frame < 382)) |
               (((frame > 367 && frame < 373) || (frame > 390 && frame < 397)) << 1);
    int ratio = g->speed*4096/(g->scale*14745>>12);
    int pitch = (ratio>>7)+randomBelow(8);
    int volume = (ratio>>6)+64;
    if (volume > 255) volume = 255;
    for (int side = 1; side <= 2; side <<= 1)
        if (volume > 0 && (feet & ~g->feet & side)) sound(g,4,volume,pitch,listener,view);
    g->feet = feet;
}

static void draw(unsigned index, RoomOrigin origin, unsigned fog, unsigned color)
{
    Groaner *g = &dogs[index].dog;
    ActorRotation extra[4];
    groanerFlex(g->motion.flex,extra);
    ActorPoseLayer layer = {.extra=extra};
    sceneModelDrawLayer(&model,position(g),g->yaw,g->motion.anim.drawFrame,g->motion.anim.drawNext,
                        0,fog,color,&layer);
    if (dogs[index].blood.count) particlesDrawPool(&dogs[index].blood,origin,fog,color);
}

const EnemySpecies groanerSpecies = {
    .type=4,.load=load,.unload=unload,.spawn=spawn,.tick=tick,.bodyShape=bodyShape,.hitShape=hitShape,
    .takeDamage=damage,.location=location,.draw=draw,.deactivate=deactivate,.soundTick=soundTick
};
