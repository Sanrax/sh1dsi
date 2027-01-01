// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S01 AirScreamer_Control_46..51 and animated collision extents.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "enemy_internal.h"
#include "enemy_air.h"
#include "audio.h"
#include "audio_spatial.h"
#include "collision.h"
#include "game_state.h"
#include "player.h"

typedef enum { Entry, Hover, Approach, Bite, Withdraw, Recoil, Fall, Dying, Dead } Action;
typedef struct {
    CameraVector p;
    int yaw, health, time, frame, next, velocity;
    Action action;
    CombatCylinder hit;
    CombatAim jaws;
    CombatSwing swing;
    unsigned sound;
} Flyer;

static SceneModel model;
static Flyer flyers[EnemySlotLimit];
static AudioTone tones[8];
static uint8_t *samples;

const SceneModel *airScreamerModel(void) { return &model; }

bool airReadModel(FILE *file, unsigned slot)
{
    const ActorAssetFormat format = {17,16,1,1,524,147,0,128,128,15,0};
    return sceneModelRead(&model,file,"SHAS",&format,6,slot,true);
}

void airReleaseModel(void) { sceneModelRelease(&model); }

static void unload(void)
{
    if (samples) audioFree(samples);
    samples = NULL;
    airReleaseModel();
}

static bool load(FILE *file, const EnemyEncounterHeader *header, const EnemyEncounter *encounter, unsigned slot)
{
    if (header->vertices || header->batches || header->corners || header->shapes ||
        !header->soundBytes || header->soundBytes > 128*1024) return false;
    if (encounter->map == Map0S01 && (encounter->count != 1 || encounter->spawns[0].slot)) return false;
    for (unsigned i = 0; i < encounter->count; i++) {
        const EnemySpawn *spawn = &encounter->spawns[i];
        if (spawn->flags != 12 || !spawn->scripted) return false;
    }
    if (!playerLoadHitReactions(file)) return false;
    samples = audioReadBank(file,tones,8,header->soundBytes);
    if (samples && airReadModel(file,slot)) return true;
    unload();
    return false;
}

static CombatPoint jawPoint(const ActorMatrix *head, int y, int z)
{
    const int16_t local[3] = {0,y,z};
    return (CombatPoint){16*(head->t[0]+actorDot(head->r[0],local)),
                         16*(head->t[1]+actorDot(head->r[1],local)),
                         16*(head->t[2]+actorDot(head->r[2],local))};
}

static void bounds(Flyer *f)
{
    // sharedData_800CAA48, remapped to parent-first rig order.
    static const uint8_t bones[] = {1,11,14,12,15,2,5,7,9};
    int s = sinLerp(f->yaw*8), c = cosLerp(f->yaw*8);
    ActorMatrix root = {.r={{c,0,s},{0,4096,0},{-s,0,c}},.t={f->p.x>>4,f->p.y>>4,f->p.z>>4}};
    ActorMatrix pose[17];
    ActorFrame motion = {actorKeyframe(&model.actor,f->frame>>12),actorKeyframe(&model.actor,f->next),f->frame&4095};
    actorBuildPoseFrom(pose,&model.actor.rig,motion,NULL,&root);
    int top = f->p.y, bottom = top;
    unsigned squared = 0;
    for (unsigned i = 0; i < sizeof bones; i++) {
        const int *p = pose[bones[i]].t;
        int x = p[0]-root.t[0], z = p[2]-root.t[2], y = 16*p[1];
        unsigned d = x*x+z*z;
        if (d > squared) squared = d;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    int extra = (bottom-top)/8;
    f->hit = (CombatCylinder){f->p.x,f->p.z,top-extra,bottom+extra,8*sqrt32(squared)};
    // Original bone 11 is joint 4 after ordered_rig moves the wing hierarchy.
    if (f->action == Bite)
        f->jaws = combatAimAt(jawPoint(&pose[4],10,-25),jawPoint(&pose[4],30,-76));
}

static void start(Flyer *f, Action action)
{
    f->action = action;
    f->time = 0;
    f->swing = (CombatSwing){0};
    // Index plus one in the MAP001 1376..1383 bank.
    if (action == Entry || action == Bite) f->sound = 4;
    if (action == Approach) f->sound = 3;
    if (action == Recoil) f->sound = 2;
    if (action == Fall) f->sound = 5;
}

static bool animate(Flyer *f)
{
    static const struct { uint16_t first, last, rate; bool loop; } clips[] = {
        [Entry]={12,25,15,false}, [Hover]={365,376,20,true}, [Approach]={365,376,20,true},
        [Bite]={12,25,15,false}, [Withdraw]={365,376,20,true}, [Recoil]={115,129,20,false},
        [Fall]={172,189,20,false}, [Dying]={81,99,10,false}, [Dead]={99,99,0,false}
    };
    unsigned first = clips[f->action].first, last = clips[f->action].last;
    unsigned offset = f->time*clips[f->action].rate;
    bool loop = clips[f->action].loop;
    if (loop) offset %= (last-first+1)*4096;
    bool end = offset >= (last-first)*4096;
    if (end && !loop) offset = (last-first)*4096;
    f->frame = first*4096+offset;
    f->next = end ? (loop ? first : last) : ((unsigned)f->frame>>12)+1;
    return end && !loop;
}

static unsigned roll(void)
{
    enemyRandomState = enemyRandomState*1664525u+1013904223u;
    return enemyRandomState>>20;
}

static void spawn(unsigned index, const EnemySpawn *point)
{
    Flyer *f = &flyers[index];
    int hp = 380*4096+100*roll();
    if (gameDifficulty() != DifficultyNormal) hp += gameDifficulty()*100*(int)roll();
    *f = (Flyer){.p={point->x,collisionFloor(point->x,point->z).height+point->y,point->z},
                 .yaw=point->yaw,.health=hp};
    start(f,Entry);
    animate(f);
    bounds(f);
}

static CombatCylinder bodyShape(unsigned index)
{
    Flyer *f = &flyers[index];
    return (CombatCylinder){f->p.x,f->p.z,f->hit.topY,f->p.y-327,f->health ? 2662 : 0};
}

static CombatCylinder hitShape(unsigned index)
{
    return flyers[index].health ? flyers[index].hit : (CombatCylinder){0};
}

static int limit(int value, int step)
{
    return value < -step ? -step : value > step ? step : value;
}

static CombatContact tick(const EnemyEncounter *encounter, unsigned index, const EnemyPlayer *player, bool grabbed)
{
    Flyer *f = &flyers[index];
    CombatContact hit = {0};
    if (f->action == Dead) return hit;
    int dt = player->dt;
    f->time += dt;
    bool end = animate(f);
    if (!f->health) {
        if (f->action == Fall) {
            int ground = collisionFloor(f->p.x,f->p.z).height;
            f->velocity += 10*dt;
            f->p.y += (f->velocity*dt)>>12;
            if (f->p.y >= ground) {
                f->p.y = ground;
                if (end) start(f,Dying);
            }
        } else if (end) {
            start(f,Dead);
            enemyRecordDefeat(encounter,index);
        }
        return hit;
    }
    int x = *player->x, z = *player->z, dx = x-f->p.x, dz = z-f->p.z;
    int distance = enemyDistance(dx,dz), floor = collisionFloor(x,z).height;
    int delta = distance ? enemyAngleDelta(combatDirection(dx,dz),f->yaw) : 0;
    if (f->action != Bite && f->action != Recoil)
        f->yaw = (f->yaw+limit(delta,dt/2))&4095;
    int step = 0;
    switch (f->action) {
    case Entry:
        if (end) start(f,Hover);
        break;
    case Hover:
        if (f->time >= 4*4096 || distance > 26624) start(f,Approach);
        break;
    case Approach:
        if (distance > 3276) step = limit(distance-3276,2*dt);
        else if (abs(delta) <= 91 && player->targetable && !grabbed) start(f,Bite);
        break;
    case Bite:
        if (end) start(f,Withdraw);
        break;
    case Withdraw:
        if (distance > 8192 || f->time >= 8192) start(f,Approach);
        else step = -dt;
        break;
    case Recoil:
        if (end) start(f,Approach);
        else step = -dt/2;
        break;
    default: break;
    }
    if (step) {
        CombatCylinder body = bodyShape(index);
        enemyMoveBody(&airScreamerSpecies,index,&body,(step*sinLerp(f->yaw*8))>>12,(step*cosLerp(f->yaw*8))>>12);
        f->p.x = body.x;
        f->p.z = body.z;
    }
    if (f->action != Bite)
        f->p.y += limit(floor-(f->action == Approach ? 4915 : 6144)-f->p.y,dt);
    if (!f->time) animate(f);
    bounds(f);
    if (f->action == Bite && player->targetable && !grabbed) {
        static const CombatMelee bite = {.rangeMax=1228,.damage=18,.first=14,.last=20};
        CombatCylinder target = {x,z,floor-6553,floor,942};
        hit = combatMelee(&bite,&f->swing,f->frame,f->jaws,&target,collisionBlocksLine,&enemyRandomState);
    }
    return hit;
}

static void damage(unsigned index, int amount, CombatPoint source, CombatPoint impulse)
{
    (void)impulse;
    (void)source;
    Flyer *f = &flyers[index];
    f->health = combatRemainingHealth(f->health,amount);
    if (!f->health) start(f,Fall);
    else if (f->action != Recoil) start(f,Recoil);
}

static EnemyLocation location(unsigned index)
{
    Flyer *f = &flyers[index];
    return (EnemyLocation){.position=f->p,.watchY=f->p.y,.alive=f->health>0,.yaw=f->yaw,.corpse=f->action==Dead};
}

static void soundTick(unsigned index, int x, int z, const CameraPose *view, int dt)
{
    (void)dt;
    Flyer *f = &flyers[index];
    if (!f->sound) return;
    AudioTone *tone = &tones[f->sound-1];
    unsigned level = f->sound == 2 || f->sound == 5 ? 196 : 128;
    f->sound = 0;
    SpatialMix mix = audioSpatialMix(view,(CameraVector){x,collisionFloor(x,z).height,z},f->p,tone->volume,level);
    if (mix.volume) audioPlayOwned(samples,samples+tone->offset,tone->bytes,tone->rate,mix.volume,mix.pan,false,0);
}

static void draw(unsigned index, RoomOrigin origin, unsigned fog, unsigned color)
{
    (void)origin;
    Flyer *f = &flyers[index];
    sceneModelDraw(&model,f->p,f->yaw,f->frame,f->next,0,fog,color);
}

const EnemySpecies airScreamerSpecies = {
    .type=2,.flying=true,.load=load,.unload=unload,.spawn=spawn,.tick=tick,.bodyShape=bodyShape,.hitShape=hitShape,
    .takeDamage=damage,.location=location,.draw=draw,.soundTick=soundTick
};
