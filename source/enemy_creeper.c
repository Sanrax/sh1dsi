// SPDX-License-Identifier: GPL-3.0-only
// USA MAP1_S02/S03, Creeper_Update, Creeper_AnimUpdate and Creeper_CollisionUpdate.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "audio.h"
#include "audio_spatial.h"
#include "collision.h"
#include "creeper_control.h"
#include "enemy_internal.h"
#include "game_state.h"
#include "particles.h"
#include "player.h"
#include "scene_model.h"

enum { Frames = 132, ShapeCount = 30 };
typedef struct {
    Creeper bug;
    CombatSwing bite;
    CombatPoint impulse;
    int damage;
    BloodPool blood;
} Actor;

static Actor actors[EnemySlotLimit];
static ActorClip clips[BugRollOnce];
static ActorCollisionKey keys[ShapeCount];
static CombatMelee bite;
static AudioTone tones[BugSoundCount];
static uint8_t *samples;
static SceneModel model;
static unsigned replies;

static void unload(void)
{
    if (samples) audioFree(samples);
    samples = NULL;
    sceneModelRelease(&model);
    replies = 0;
}

static bool load(FILE *file, const EnemyEncounterHeader *h, const EnemyEncounter *encounter, unsigned slot)
{
    const ActorAssetFormat format = {26,25,1,0,Frames,228,0,128,128,15,0};
    if ((h->map != MapOtherworldGround && h->map != MapOtherworldUpper) ||
        h->vertices || h->batches || h->corners || h->shapes != ShapeCount ||
        !h->soundBytes || h->soundBytes > 128*1024) return false;
    for (unsigned i = 0; i < encounter->count; i++) {
        const EnemySpawn *spawn = &encounter->spawns[i];
        unsigned step = spawn->flags;
        if (spawn->scripted || spawn->slot < 16 || spawn->slot >= (h->map == MapOtherworldGround ? 26 : 25) ||
            (step && step != 3 && step != 12 && step != 13)) return false;
    }
    uint16_t hit[7];
    if (fread(clips,sizeof clips,1,file) != 1 || fread(keys,sizeof keys,1,file) != 1 ||
        fread(hit,sizeof hit,1,file) != 1) return false;
    for (unsigned i = 0; i < BugRollOnce; i++) {
        const ActorClip *clip = &clips[i];
        if (clip->first >= clip->last || clip->last >= Frames || clip->reserved || clip->link > BugRollOnce ||
            clip->blendRate <= 0 || clip->blendRate > 64*4096 || clip->rate <= 0 || clip->rate > 60*4096)
            return false;
    }
    for (unsigned i = 0; i < ShapeCount; i++) {
        const ActorCollisionKey *k = &keys[i];
        if (k->topY < -4096 || k->topY > k->hitBottomY || k->hitBottomY > k->bodyBottomY ||
            k->bodyBottomY > 0 || k->aimY < k->topY || k->aimY > k->bodyBottomY ||
            k->hitRadius <= 0 || k->hitRadius > k->bodyRadius || k->bodyRadius > 4096 ||
            abs(k->hitX) > 4096 || abs(k->hitZ) > 4096 || abs(k->bodyX) > 4096 || abs(k->bodyZ) > 4096)
            return false;
    }
    if (hit[0] > 4096 || hit[1] >= hit[0] || !hit[2] || hit[2] > 100 ||
        hit[3] > 4096 || hit[4] > 4096 || hit[5] > 4096 || hit[6] > 4096) return false;
    bite = (CombatMelee){hit[1],hit[0],hit[2],9,11,{hit[3],hit[4],hit[5]},false,hit[6]};
    if (!playerLoadFootReactions(file)) return false;
    samples = audioReadBank(file,tones,BugSoundCount,h->soundBytes);
    if (samples && sceneModelRead(&model,file,"SHCO",&format,4,slot,true)) return true;
    unload();
    return false;
}

// Indices into the contiguous key tables starting at sharedData_800E0F78_1_s02.
// The stun and roll variants reuse their opening frames after a second hit.
static void animate(Creeper *c, int dt)
{
    ActorMotion *m = &c->anim;
    const ActorClip *clip = &clips[m->status/2-1];
    actorMotionStep(m,clip,clip->rate,dt);
    bool active = m->status&1;
    unsigned first, next, key = m->time>>12;
    switch (m->status/2) {
    case BugRecover:
        if (active) {
            c->lastStatus = m->status;
            first = key;
            next = key+1;
        } else { first = 4; next = 0; }
        break;
    case BugBite: first = active ? 4 : 28; next = 4; break;
    case BugDeath: first = active ? 5 : c->lastStatus == 2*BugStumbleOnce+1 ? 17 : 25; next = 5; break;
    case BugDead: first = next = 5; break;
    case BugRollDeath: first = active ? 6 : c->lastStatus == 2*BugRollOnce+1 ? 24 : 26; next = 6; break;
    case BugRolledDead: first = next = 6; break;
    case BugStumble:
    case BugStumbleOnce:
        first = next = 7;
        if (active) {
            int i = (int)key-50;
            first += i-(i>=10)-(i>=11)-(i>=12);
            next += i+1-(i>=9)-(i>=10)-(i>=11);
        }
        break;
    case BugRoll:
    case BugRollOnce:
        first = active ? 18+key-64 : 18;
        next = first+active;
        break;
    case BugStunned: first = active ? 25 : 17; next = 25; break;
    case BugRolling: first = active ? 26 : 24; next = 26; break;
    case BugRest:
        if (active) c->lastStatus = m->status;
        first = active ? 27 : 29;
        next = 27;
        break;
    case BugWindup: first = active ? 28 : 29; next = 28; break;
    case BugScuttle:
        first = next = 29;
        if (!active && c->lastStatus == 2*BugRest+1) first = 27;
        if (!active && c->lastStatus == 2*BugRecover+1) first = 0;
        break;
    default: return;
    }
    if (first < ShapeCount && next < ShapeCount)
        c->shape = actorCollisionBlend(&keys[first],&keys[next],active ? m->time&4095 : m->alpha);
}

static void spawn(unsigned index, const EnemySpawn *point)
{
    Actor *a = &actors[index];
    *a = (Actor){0};
    CombatPoint pos = {point->x,collisionFloor(point->x,point->z).height,point->z};
    creeperInit(&a->bug,pos,point->yaw,point->flags,gameDifficulty());
    animate(&a->bug,0);
}

static bool attacking(unsigned index)
{
    return actors[index].bug.state == BugAttack;
}

static ActorCollision shapes(const Creeper *c)
{
    return actorCollisionWorld(&c->shape,c->pos,c->yaw);
}

static CombatCylinder bodyShape(unsigned index)
{
    Creeper *c = &actors[index].bug;
    return c->health < 0 ? (CombatCylinder){0} : shapes(c).body;
}

static bool alive(const Actor *a)
{
    // A second hit ends either stun path regardless of damage. Expose the
    // pending kill to damageEnemy before next tick consumes the impulse.
    return a->bug.health > a->damage && !(a->bug.state == BugStun && a->damage);
}

static CombatCylinder hitShape(unsigned index)
{
    Actor *a = &actors[index];
    return alive(a) ? shapes(&a->bug).hit : (CombatCylinder){0};
}

static void damage(unsigned index, int amount, CombatPoint source, CombatPoint impulse)
{
    (void)source;
    Actor *a = &actors[index];
    a->damage += amount;
    a->impulse.x += impulse.x;
    a->impulse.y += impulse.y;
    a->impulse.z += impulse.z;
}

static CameraVector position(const Creeper *c)
{
    return (CameraVector){c->pos.x,c->pos.y,c->pos.z};
}

static EnemyLocation location(unsigned index)
{
    Actor *a = &actors[index];
    Creeper *c = &a->bug;
    return (EnemyLocation){.position=position(c),.watchY=c->pos.y+c->shape.aimY,
        .alive=alive(a),.yaw=c->yaw,.finishRadius=c->state == BugStun ? 2662 : 0,
        .unaware=!c->detected,.corpse=c->health<0};
}

static void signalGroup(const EnemyEncounter *encounter, unsigned index, bool call)
{
    const Creeper *c = &actors[index].bug;
    for (unsigned i = 0; i < EnemySlotLimit; i++) {
        if (i == index || !encounter->slots[i].active) continue;
        Creeper *other = &actors[i].bug;
        int x = c->pos.x-other->pos.x, z = c->pos.z-other->pos.z;
        if (abs(x) > 65536 || abs(z) > 65536 ||
            ((int64_t)x*x>>12)+((int64_t)z*z>>12) > 16*16*4096) continue;
        if (!call) other->flags |= BugAlerted;
        else if (other->state == BugIdle && (other->flags & BugCalls)) {
            other->chirp = 0;
            other->flags |= BugReply;
            replies++;
        }
    }
}

static void move(unsigned index, CreeperStep step, int dt, CombatPoint player)
{
    Creeper *c = &actors[index].bug;
    int distance = (int64_t)dt*c->speed>>12;
    CombatPoint offset = enemyAhead((CombatPoint){step.x,0,step.z},c->heading,distance);
    CombatCylinder body = shapes(c).body;
    int x = body.x, z = body.z;
    enemyMoveBody(&creeperSpecies,index,&body,offset.x,offset.z);
    if (c->health >= 0) enemyYieldToPlayer(&body,player);
    c->pos.x += body.x-x;
    c->pos.z += body.z-z;
    c->pos.y += (int64_t)dt*c->fall>>12;
    int floor = collisionFloor(c->pos.x,c->pos.z).height;
    if (c->pos.y >= floor) {
        c->pos.y = floor;
        c->fall = 0;
    }
    if (c->fall) c->flags |= BugAirborne;
    else c->flags &= ~BugAirborne;
}

static CombatContact tick(const EnemyEncounter *encounter, unsigned index, const EnemyPlayer *player, bool grabbed)
{
    Actor *a = &actors[index];
    Creeper *c = &a->bug;
    CombatContact hit = {0};
    int dt = player->dt;
    if (!dt) return hit;
    int x = *player->x, z = *player->z;
    CreeperTarget target = {.player={x,collisionFloor(x,z).height,z},.dt=dt,.index=index,
        .noise=playerNoise(),.available=player->targetable && !grabbed && !enemyAttackActive()};
    if (a->damage) {
        creeperHurt(c,target.player,a->impulse);
        // A single 200-point blow persists into the second damage check.
        if (a->damage < 200*4096 || !c->health) {
            a->damage = 0;
            a->impulse = (CombatPoint){0};
        }
    }
    unsigned old = c->flags;
    CreeperStep step = creeperControl(c,&target,clips[BugStumble-1].rate,replies != 0);
    if (step.call) signalGroup(encounter,index,true);
    if (step.reply && replies) replies--;
    if (step.strike) {
        signalGroup(encounter,index,false);
        if (player->targetable && !grabbed) {
            // Creeper_CollisionUpdate replaces box.field_8 with Q12(-0.16)
            // after installing the cylinder. Only the attack origin uses it.
            CombatPoint origin = {c->pos.x,c->pos.y-655,c->pos.z};
            CombatAim aim = {origin,c->yaw,combatDirection(1638,target.player.y-c->pos.y-c->shape.bodyBottomY)};
            CombatCylinder harry = {x,z,target.player.y-6553,target.player.y,942};
            hit = combatMelee(&bite,&a->bite,c->anim.time,aim,&harry,collisionBlocksLine,&enemyRandomState);
            if (hit.stagger) {
                hit.feet = true;
                hit.pushYaw = c->yaw;
            }
        }
    } else a->bite = (CombatSwing){0};
    if ((c->flags & ~old) & BugSettled) {
        enemyRecordDefeat(encounter,index);
        bloodStart(&a->blood,2*BugRecoil+(c->anim.status != 2*BugDead+1),c->pos,c->yaw);
    }
    if (a->blood.count) particlesPoolTick(&a->blood,dt);
    if (!(c->flags & BugSettled)) move(index,step,dt,target.player);
    animate(c,dt);
    return hit;
}

static void soundTick(unsigned index, int x, int z, const CameraPose *view, int dt)
{
    (void)dt;
    Creeper *c = &actors[index].bug;
    if (!c->sounds) return;
    CameraVector listener = {x,collisionFloor(x,z).height,z};
    for (unsigned i = 0; i < BugSoundCount; i++) {
        if (!(c->sounds & (1u<<i))) continue;
        AudioTone tone = tones[i];
        SpatialMix mix = audioSpatialMix(view,listener,position(c),tone.volume,128);
        if (mix.volume)
            audioPlayOwned(samples,samples+tone.offset,tone.bytes,tone.rate,mix.volume,mix.pan,false,0);
    }
    c->sounds = 0;
}

static void draw(unsigned index, RoomOrigin origin, unsigned fog, unsigned color)
{
    Actor *a = &actors[index];
    Creeper *c = &a->bug;
    sceneModelDraw(&model,position(c),c->yaw,c->anim.drawFrame,c->anim.drawNext,0,fog,color);
    if (a->blood.count) particlesDrawPool(&a->blood,origin,fog,color);
}

const EnemySpecies creeperSpecies = {
    .type=11,.yields=true,.load=load,.unload=unload,.spawn=spawn,.tick=tick,.bodyShape=bodyShape,.hitShape=hitShape,
    .takeDamage=damage,.location=location,.draw=draw,.soundTick=soundTick,.attacking=attacking,
    .prepareSpawn=schoolCreeperSpawn
};
