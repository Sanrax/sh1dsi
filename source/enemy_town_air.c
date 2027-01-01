// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 AirScreamer_Update and sharedFunc_800D2274, 800D7EBC.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "air_control.h"
#include "air_pose.h"
#include "audio.h"
#include "audio_spatial.h"
#include "enemy_air.h"
#include "enemy_internal.h"
#include "game_state.h"
#include "player.h"
#include "particles.h"

typedef struct {
    AirScreamer bird;
    AirPose pose;
    CombatSwing swing;
    CameraVector soundAt;
    unsigned sounds;
    BloodPool blood;
} Flyer;

static Flyer streetBirds[EnemySlotLimit];
static AirTracks tracks;
static AirFlight flight;
static CollisionCeilings ceilings;
static CombatMelee attacks[3];
static AudioTone tones[11];
static uint8_t *samples;
static int callHandle;

static void unload(void)
{
    if (samples) audioFree(samples);
    samples = NULL;
    callHandle = -1;
    airReleaseModel();
}

static bool load(FILE *file, const EnemyEncounterHeader *header, const EnemyEncounter *encounter, unsigned slot)
{
    if (encounter->map != MapOldTown || header->vertices || header->batches || header->corners ||
        header->shapes || !header->soundBytes || header->soundBytes > 160*1024) return false;
    for (unsigned i = 0; i < encounter->count; i++) {
        const EnemySpawn *s = &encounter->spawns[i];
        if (!s->flags || s->flags > 11 || s->scripted || s->slot >= 16) return false;
    }
    if (!collisionCeilingsRead(&ceilings,file) || !airTracksRead(file,&tracks)) return false;
    for (unsigned i = 0; i < 3; i++) {
        struct { uint16_t max, min, damage, x, y, z, shock; uint8_t start, length; } hit;
        if (fread(&hit,sizeof hit,1,file) != 1 || hit.max > 4096 || hit.min >= hit.max ||
            !hit.damage || hit.damage > 100 || hit.x > 4096 || hit.y > 4096 || hit.z > 4096 ||
            hit.shock > 4096 || !hit.length) return false;
        int first = tracks.clips[i].first+hit.start;
        if (first+hit.length > tracks.clips[i].last) return false;
        attacks[i] = (CombatMelee){hit.min,hit.max,hit.damage,first,first+hit.length,
                                   {hit.x,hit.y,hit.z},false,hit.shock};
    }
    flight = (AirFlight){0};
    callHandle = -1;
    samples = audioReadBank(file,tones,11,header->soundBytes);
    if (samples && airReadModel(file,slot)) return true;
    unload();
    return false;
}

static void spawn(unsigned index, const EnemySpawn *point)
{
    Flyer *f = &streetBirds[index];
    *f = (Flyer){0};
    // Game_NpcRoomInitSpawn and Chara_Spawn both sample the surface
    // before AirScreamer_Init captures home and computes the first bounds.
    Floor floor = collisionFloor(point->x,point->z);
    CombatPoint home = {point->x,floor.height,point->z};
    airInit(&f->bird,&tracks,home,point->yaw,point->slot,point->flags,gameDifficulty(),floor);
    airBuildPose(&f->pose,&f->bird,&airScreamerModel()->actor,&tracks,false);
}

static CombatCylinder bodyShape(unsigned index) { return streetBirds[index].pose.shape.body; }

static CombatCylinder hitShape(unsigned index)
{
    Flyer *f = &streetBirds[index];
    return f->bird.health > 0 ? f->pose.shape.hit : (CombatCylinder){0};
}

static void damage(unsigned index, int amount, CombatPoint source, CombatPoint impulse)
{
    (void)source;
    AirScreamer *a = &streetBirds[index].bird;
    a->damage += amount;
    a->impulse.x += impulse.x;
    a->impulse.y += impulse.y;
    a->impulse.z += impulse.z;
}

static CameraVector position(const AirScreamer *a)
{
    return (CameraVector){a->pos.x,a->pos.y,a->pos.z};
}

static EnemyLocation location(unsigned index)
{
    Flyer *f = &streetBirds[index];
    AirScreamer *a = &f->bird;
    // func_8007F95C gives a downed Air Screamer a 1.2 m finishing radius.
    return (EnemyLocation){.position=position(a),.watchY=f->pose.aimY,.alive=a->health>0,
        .yaw=a->rotation.y,.finishRadius=a->down ? 4915 : 0,.unaware=!a->hit,.corpse=a->health<0};
}

static void queueSounds(Flyer *f)
{
    AirScreamer *a = &f->bird;
    unsigned flags = a->flags;
    if (flags & (1<<16)) return;
    if (flags & 0x48) flags = (flags & ~0x48u) | (a->health <= 0 ? 64 : 8);
    if (flags & (1<<28)) flags &= ~0x7cu;
    else if (flags & 64) {
        flags &= ~0x3cu;
        if (callHandle >= 0) audioStop(callHandle);
        callHandle = -1;
    }
    f->sounds |= flags & 0x7ff;
    f->soundAt = position(a);
}

static CombatContact strike(Flyer *f, const AirTarget *player)
{
    AirScreamer *a = &f->bird;
    unsigned clip = a->anim.status/2;
    if (!(a->anim.status&1) || clip < AirStandBite || clip > AirGlideScratch ||
        (a->state != 12 && a->state != 25 && a->state != 40)) {
        f->swing = (CombatSwing){0};
        a->hitFlags = 0;
        return (CombatContact){0};
    }
    if (!player->available) return (CombatContact){0};
    bool scratch = clip == AirGlideScratch;
    CombatAim aim = airStrikeAim(&f->pose,&tracks,scratch);
    CombatCylinder target = {player->pos.x,player->pos.z,player->pos.y+player->top,player->pos.y,942};
    CombatContact hit = combatMelee(&attacks[clip-1],&f->swing,a->anim.time,aim,&target,
                                    collisionBlocksLine,&enemyRandomState);
    if (hit.damage) {
        a->flags |= scratch ? 2 : 1;
        a->hitFlags = -1;
    }
    return hit;
}

static CombatContact tick(const EnemyEncounter *encounter, unsigned index, const EnemyPlayer *player, bool grabbed)
{
    Flyer *f = &streetBirds[index];
    AirScreamer *a = &f->bird;
    int dt = player->dt;
    if (dt <= 0) return (CombatContact){0};
    int x = *player->x, z = *player->z;
    AirTarget p = {.pos={x,collisionFloor(x,z).height,z},.yaw=player->yaw,.dt=dt,
        .radius=1228,.top=-6553,.offset=-4505,.noise=playerNoise(),.aimTime=playerAimTime(),
        .available=player->targetable && !grabbed,.difficulty=gameDifficulty(),
        .dark=lightingDark(),.flashlight=lightingAllowsFlashlight() && lightingEnabled()};
    p.speed = playerMotion(&p.heading);
    p.aiming = p.aimTime > 0;
    p.targeted = p.aiming && enemyAimedAt(index,p.pos,p.yaw);
    collisionCeilingsSelect(&ceilings,x,z);
    Floor floor = collisionFloor(a->pos.x,a->pos.z);
    if (floor.type != 0 && floor.type != 7 && floor.type != 12) a->floorHeight = floor.height;
    queueSounds(f);
    airFrameFlags(a,&tracks,floor);
    CombatCylinder bodies[EnemySlotLimit];
    flight.flags = 0;
    AirControl control = {.actor=a,.flight=&flight,.tracks=&tracks,.player=&p,.ceilings=&ceilings,
                          .self=index,.bodies=bodies,.count=enemyOtherBodies(index,bodies)};
    bool living = a->health > 0;
    a->weapon = encounter->slots[index].impact;
    airControl(&control);
    // The control scales incoming damage. Count a kill only when it actually consumes the last HP.
    if (living && a->health <= 0)
        gameRecordKill(a->weapon == HitBullet || a->weapon == HitHeavyShot ? ShootingKill : FightingKill);
    if (control.persist) enemyRecordDefeat(encounter,index);
    if (control.blood) bloodStart(&f->blood, 2*AirStandFall+1, a->pos, a->rotation.y);
    if (f->blood.count) particlesPoolTick(&f->blood,dt);
    if (control.splash) f->sounds |= 1<<11;
    if (control.summon && dt < 4*4096/60) enemySummon(encounter,a->slot+1,x+20*4096,z,10);
    airFly(a,&flight,&tracks,&ceilings,dt);
    floor = collisionFloor(a->pos.x,a->pos.z);
    airAnimate(&tracks,&a->anim,false,a->speed,a->rotationSpeed.y,a->fall,floor.height-a->pos.y,a->health,dt);
    airBuildPose(&f->pose,a,&airScreamerModel()->actor,&tracks,flight.flags<0);
    CombatContact hit = strike(f,&p);
    if (a->health > 0) enemySeparatePlayer(player,f->pose.shape.body);
    return hit;
}

static void soundTick(unsigned index, int x, int z, const CameraPose *view, int dt)
{
    (void)dt;
    Flyer *f = &streetBirds[index];
    if (!f->sounds) return;
    CameraVector listener = {x,collisionFloor(x,z).height,z};
    for (unsigned flags = f->sounds; flags; flags &= flags-1) {
        unsigned i = __builtin_ctz(flags);
        AudioTone *tone = &tones[i == 10 ? 1 : i == 11 ? 10 : i];
        unsigned level = i == 11 ? 128 : tracks.volume[i];
        SpatialMix mix = audioSpatialMix(view,listener,f->soundAt,tone->volume,level);
        if (!mix.volume) continue;
        int handle = audioPlayOwned(samples,samples+tone->offset,tone->bytes,tone->rate,mix.volume,mix.pan,false,0);
        if (i == 2) callHandle = handle;
    }
    f->sounds = 0;
}

static void draw(unsigned index, RoomOrigin origin, unsigned fog, unsigned color)
{
    const AirPose *pose = &streetBirds[index].pose;
    CameraVector p = {pose->origin.x,pose->origin.y,pose->origin.z};
    sceneModelDrawPose(airScreamerModel(),p,0,pose->bones,0,fog,color);
    if (streetBirds[index].blood.count) particlesDrawPool(&streetBirds[index].blood,origin,fog,color);
}

const EnemySpecies townAirSpecies = {
    .type=2,.flying=true,.load=load,.unload=unload,.spawn=spawn,.tick=tick,.bodyShape=bodyShape,
    .hitShape=hitShape,.takeDamage=damage,.location=location,.draw=draw,.soundTick=soundTick
};
