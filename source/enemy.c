// SPDX-License-Identifier: GPL-3.0-only
// Grey Child movement and attacks adapted from the original Stalker controls.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "actor_asset.h"
#include "collision.h"
#include "enemy.h"
#include "game_state.h"
#include "player.h"
#include "vram_layout.h"

enum { MaxEnemies = 6, GreyChild = 8, Bones = 16, TextureBytes = 8192 };
enum { EnemyRadius = 1024, PlayerRadius = 1228 };
typedef enum { Patrol, Pursuit, Swipe, GrabStart, HoldFront, HoldBack, Release, Recoil, Fall, Dead } EnemyAction;
typedef struct { int32_t x, z; uint16_t yaw; uint8_t slot, flags; int8_t difficulty; uint8_t pad[3]; } Spawn;
typedef struct {
    int x, y, z, yaw, speed, health;
    int frame, from, blend, alert, lost, heading, drain, escape;
    EnemyAction action;
    bool active, struck;
} Enemy;
typedef struct { unsigned first, last, rate, blend; bool loop; } Clip;
static const Clip clips[] = {
    [Patrol] = {477,506,0,4,true}, [Pursuit] = {477,506,0,4,true},
    [Swipe] = {50,69,24,16,false}, [GrabStart] = {461,476,48,48,false},
    [HoldFront] = {83,95,13,32,true}, [HoldBack] = {70,82,13,32,true},
    [Release] = {96,106,8,16,false}, [Recoil] = {362,377,12,16,false},
    [Fall] = {395,406,15,16,false}, [Dead] = {360,361,0,16,false}
};
static ActorAsset model;
static Spawn spawns[MaxEnemies];
static Enemy enemies[MaxEnemies];
static unsigned spawnCount;
static MapOverlay overlay;
static int grabbed = -1;
static uint32_t randomState;

_Static_assert(sizeof(Spawn) == 16, "enemy spawn record");

static unsigned roll(void)
{
    randomState = randomState*1664525u+1013904223u;
    return randomState >> 17;
}

static int distanceTo(int dx, int dz)
{
    return 16*sqrt32((dx/16)*(dx/16)+(dz/16)*(dz/16));
}

static int angleDelta(int target, int current) { return ((target-current+2048)&4095)-2048; }

static int approach(int value, int target, int step)
{
    int d = target-value;
    return value + (d < -step ? -step : d > step ? step : d);
}

void enemyUnload(void)
{
    actorReleaseAsset(&model);
    spawnCount = 0;
    grabbed = -1;
}

bool enemyLoad(FILE *file, MapOverlay map)
{
    struct { char magic[4]; uint16_t vertices, batches; uint32_t corners; uint16_t count; uint8_t map, type; } h;
    static const ActorAssetFormat format = {
        .boneCount = Bones, .rotationCount = 15, .translationCount = 1, .translationShift = 1,
        .frameCount = 507, .frameBytes = 138, .textureWidth = 128, .textureHeight = 128, .paletteMask = 3
    };
    _Static_assert(sizeof h == 16, "enemy encounter header");
    Spawn loadedSpawns[MaxEnemies];
    ActorAsset loaded = {0};
    bool valid = fread(&h, sizeof h, 1, file) == 1 && !memcmp(h.magic, "SHEC", 4) &&
                 h.map == map && h.type == GreyChild && h.count && h.count <= MaxEnemies &&
                 fread(loadedSpawns, sizeof(Spawn), h.count, file) == h.count;
    uint32_t used = 0;
    for (unsigned i = 0; valid && i < h.count; i++) {
        const Spawn *s = &loadedSpawns[i];
        valid = s->slot < 32 && !(used & (1u<<s->slot)) && s->yaw < 4096 &&
                (s->flags == 3 || s->flags == 11) && s->difficulty >= DifficultyEasy &&
                s->difficulty <= DifficultyHard && s->x > -4096*1024 && s->x < 4096*1024 &&
                s->z > -4096*1024 && s->z < 4096*1024;
        if (valid) used |= 1u<<s->slot;
    }
    valid = valid && actorReadAsset(file, &loaded, &format, h.vertices, h.batches, h.corners);
    uint16_t palettes[4*16];
    uint8_t *texture = valid ? malloc(TextureBytes) : NULL;
    valid = texture && fread(palettes, sizeof palettes, 1, file) == 1 &&
            fread(texture, TextureBytes, 1, file) == 1 &&
            playerLoadEnemyDamage(file) && fgetc(file) == EOF && !ferror(file) &&
            uploadTextureBankD(SharedActorTextureOffset, texture, TextureBytes,
                               ActorFirstPalette, palettes, sizeof palettes);
    free(texture);
    if (!valid) {
        actorReleaseAsset(&loaded);
        return false;
    }
    enemyUnload();
    model = loaded;
    overlay = map;
    spawnCount = h.count;
    memcpy(spawns, loadedSpawns, h.count*sizeof(Spawn));
    memset(enemies, 0, sizeof enemies);
    randomState = 0x1624eu;
    return true;
}

static void start(Enemy *e, EnemyAction action)
{
    e->from = e->frame >> 12;
    e->action = action;
    e->frame = clips[action].first*4096;
    e->blend = 4096;
    e->struck = false;
}

static void move(Enemy *e, int distance)
{
    collisionMoveActor(&e->x, &e->z, (sinLerp(e->yaw*8)*distance)>>12,
                       (cosLerp(e->yaw*8)*distance)>>12, e->y, EnemyRadius);
    e->y = collisionFloor(e->x, e->z).height;
}

static bool advance(Enemy *e, int dt)
{
    const Clip *clip = &clips[e->action];
    if (e->blend) {
        e->blend = approach(e->blend, 0, clip->blend*dt);
        return false;
    }
    int speed = abs(e->speed) > 409 ? abs(e->speed) : 409;
    int rate = clip->rate*4096;
    if (e->action == Patrol || e->action == Pursuit || (e->action == Swipe && e->frame >= 66*4096))
        rate = (speed*125624LL)>>12;
    if (e->action == Swipe && e->frame >= 59*4096 && e->frame < 66*4096) rate = 32*4096;
    e->frame += ((int64_t)rate*dt)>>12;
    if (e->frame < (int)(clip->last+1)*4096) return false;
    if (clip->loop) e->frame -= (clip->last+1-clip->first)*4096;
    else e->frame = clip->last*4096;
    return !clip->loop;
}

static void turn(Enemy *e, int heading, int change, int iterations)
{
    for (int i = 0; i < iterations; i++)
        e->yaw = approach(e->yaw, e->yaw+angleDelta(heading, e->yaw), change)&4095;
}

static void navigate(Enemy *e, const Spawn *s, int dx, int dz, int heading, int distance,
                     bool visible, int dt, bool canAttack, bool grabInProgress)
{
    int angle = abs(angleDelta(heading, e->yaw));
    if (e->action == Patrol) {
        e->speed = approach(e->speed, 2867, dt/2);
        if (visible) {
            e->lost = 0;
            bool pursue = (!(roll()&15) && e->alert > 10240) || (!(roll()&31) && distance > 11264);
            if (pursue) e->action = Pursuit;
            else e->alert += dt;
        }
        if (!(roll()&511) || abs(e->x-s->x) > 16384 || abs(e->z-s->z) > 16384)
            e->heading = combatDirection(s->x-e->x+(int)(roll()&32767)-16384,
                                         s->z-e->z+(int)(roll()&32767)-16384);
        if (collisionBlocksLine(e->x, e->z, e->x+sinLerp(e->yaw*8), e->z+cosLerp(e->yaw*8)))
            e->heading = (e->yaw+2048)&4095;
        turn(e, e->heading, dt/8, 1);
        return;
    }
    if (!visible) e->lost += dt;
    else e->lost = 0;
    if (e->lost > 4915) {
        e->heading = e->yaw;
        e->action = Patrol;
        return;
    }
    e->speed = approach(e->speed, (2048-angle)*2, dt/2);
    turn(e, heading, dt/4, distance < 5632 ? 3+(angle > 1024) : 1);
    if (canAttack && abs(dx) <= 4096 && abs(dz) <= 4096) {
        bool swipe = grabInProgress || ((roll()&3) != 0) == (s->flags == 11);
        if (swipe && distance < 3686 && (distance > 2867 || !(roll()&3)) && angle < 1024) {
            start(e, Swipe);
            return;
        }
        if (!swipe && distance < 4096 && distance > 2048 && angle < 682) {
            start(e, GrabStart);
            return;
        }
    }
    if (distance < 2867) {
        e->heading = e->yaw;
        e->action = Patrol;
    }
}

static void finishFall(Enemy *e, unsigned slot)
{
    start(e, Dead);
    // Original Hard saves keep a defeated enemy alive about 30% of the time.
    if (gameDifficulty() == DifficultyHard) {
        unsigned r = roll();
        if ((((r*2)^r)>>3 & 4095) < 1228) return;
    }
    gameEnemyDefeat(overlay, slot);
}

static CombatContact attack(Enemy *e, unsigned index, int playerYaw, int distance, int heading,
                            bool visible, bool struggle, bool alive, int dt)
{
    CombatContact hit = {0};
    int key = e->frame>>12;
    int angle = abs(angleDelta(heading, e->yaw));
    if (e->action == Swipe) {
        if (key >= 50 && key <= 61) {
            turn(e, heading, dt/12, 6);
            int target = distance > 3686 ? 2867 : distance < 2867 ? -2867 : 0;
            e->speed = approach(e->speed, target, dt*(target ? 1 : 6));
        } else e->speed = key <= 64 ? 0 : approach(e->speed, 0, 6*dt);
        if (alive && !e->blend && !e->struck && key >= 62 && key <= 64 && visible && angle < 1024 &&
            distance <= 3686+PlayerRadius && distance >= 2867-PlayerRadius) {
            e->struck = true;
            hit = (CombatContact){15*4096*(85+(int)(roll()%32))/100, e->yaw, true, false};
        }
        if (advance(e, dt)) start(e, Patrol);
    } else if (e->action == GrabStart) {
        turn(e, heading, dt/8, 3);
        e->speed = approach(e->speed, 0, 3*dt/2);
        if (!e->blend && key >= 472 && key <= 476 && alive && grabbed < 0 &&
            visible && angle < 1024 && distance <= 2457+PlayerRadius && distance >= 1228-PlayerRadius) {
            bool behind = abs(angleDelta(e->yaw, playerYaw)) <= 1024;
            start(e, behind ? HoldBack : HoldFront);
            e->drain = 4096;
            e->escape = 0;
            grabbed = index;
        } else if (advance(e, dt) || distance > 8192) start(e, Release);
    } else if (e->action == HoldFront || e->action == HoldBack) {
        int escape = e->action == HoldFront ? 1400 : 1600;
        escape = escape*(2+gameDifficulty())/2;
        e->yaw = heading;
        int target = e->action == HoldFront ? 2170 : 1556;
        move(e, approach(0, distance-target, dt));
        e->speed = 0;
        if (struggle) e->escape += dt;
        if (!alive || e->escape >= escape || distance > 3276) {
            grabbed = -1;
            start(e, Release);
        } else {
            e->drain += dt;
            if (e->drain > 6144) {
                hit.damage = 12*4096*(85+(int)(roll()%32))/100;
                e->drain = roll()%2048;
            }
        }
        advance(e, dt);
    } else if (advance(e, dt)) {
        if (e->action == Fall) finishFall(e, spawns[index].slot);
        else if (e->action != Dead) start(e, Patrol);
    }
    return hit;
}

bool enemyGrabbed(void) { return grabbed >= 0; }
bool enemyGrabFromBehind(void) { return grabbed >= 0 && enemies[grabbed].action == HoldBack; }

int enemyGrabFacing(int playerYaw)
{
    if (grabbed < 0) return playerYaw;
    int heading = enemies[grabbed].yaw+(enemyGrabFromBehind() ? 0 : 2048);
    return approach(playerYaw, playerYaw+angleDelta(heading, playerYaw), 128)&4095;
}

CombatContact enemyTick(int *x, int *z, int yaw, int health, int dt, bool struggle)
{
    CombatContact result = {0};
    bool grabInProgress = enemyGrabbed();
    for (unsigned i = 0; i < spawnCount; i++)
        grabInProgress |= enemies[i].active && enemies[i].action == GrabStart;
    for (unsigned i = 0; i < spawnCount; i++) {
        Enemy *e = &enemies[i];
        const Spawn *s = &spawns[i];
        if (!e->active) {
            if (s->difficulty > gameDifficulty() || !gameEnemyAlive(overlay, s->slot) ||
                abs(s->x-*x) > 22*4096 || abs(s->z-*z) > 22*4096 ||
                distanceTo(s->x-*x, s->z-*z) > 22*4096) continue;
            *e = (Enemy){.x=s->x, .z=s->z, .yaw=s->yaw, .heading=s->yaw,
                         .y=collisionFloor(s->x,s->z).height, .alert=10240,
                         .frame=477*4096, .active=true,
                         .health=(gameDifficulty() == DifficultyHard ? 600 : 350)*4096};
        }
        if (e->action == Dead) {
            advance(e, dt);
            continue;
        }
        int dx = *x-e->x, dz = *z-e->z;
        int distance = distanceTo(dx, dz);
        int heading = distance ? combatDirection(dx, dz) : e->yaw;
        bool visible = distance < 15*4096 && !collisionBlocksLine(e->x,e->z,*x,*z);
        if (e->action <= Pursuit) {
            int range = 30720 + 15*(2048-abs(angleDelta(heading, e->yaw)));
            bool noticed = visible && (distance <= range || distance < 4096);
            bool canAttack = health > 0 && abs(collisionFloor(*x,*z).height-e->y) <= 1228;
            navigate(e, s, dx, dz, heading, distance, noticed, dt, canAttack && visible, grabInProgress);
            grabInProgress |= e->action == GrabStart;
            advance(e, dt);
        } else {
            CombatContact hit = attack(e, i, yaw, distance, heading, visible, struggle, health > 0, dt);
            if (hit.stagger) result = (CombatContact){result.damage+hit.damage, hit.pushYaw, true, false};
            else result.damage += hit.damage;
        }
        move(e, (e->speed*dt)>>12);
        if (!enemyGrabbed() && e->health > 0 && distance > 0 && distance < EnemyRadius+PlayerRadius) {
            int overlap = EnemyRadius+PlayerRadius-distance;
            collisionMove(x, z, dx*overlap/distance, dz*overlap/distance, collisionFloor(*x,*z).height);
        }
    }
    return result;
}

void enemyShot(const CombatFirearm *firearm, int x, int z, int yaw)
{
    Enemy *best = NULL;
    int closest = firearm->range+EnemyRadius;
    for (unsigned i = 0; i < spawnCount; i++) {
        Enemy *e = &enemies[i];
        if (!e->active || !e->health || abs(e->x-x) > closest || abs(e->z-z) > closest) continue;
        int distance = distanceTo(e->x-x, e->z-z);
        if (distance < closest && abs(angleDelta(combatDirection(e->x-x,e->z-z),yaw)) <= firearm->aimAngle &&
            !collisionBlocksLine(x,z,e->x,e->z)) {
            best = e;
            closest = distance;
        }
    }
    if (!best) return;
    CombatCylinder cylinder = {best->x, best->z, best->y-4920, best->y-204, EnemyRadius};
    int damage = combatFire(firearm, (CombatPoint){x, collisionFloor(x,z).height, z}, yaw,
                            &cylinder, collisionBlocksLine, &randomState);
    if (!damage) return;
    best->health = combatRemainingHealth(best->health, damage*4096);
    if (grabbed >= 0 && &enemies[grabbed] == best) grabbed = -1;
    best->speed = 0;
    start(best, best->health ? Recoil : Fall);
}

bool enemyCameraFocus(int x, int z, CameraFocus *focus)
{
    bool found = false;
    for (unsigned i = 0; i < spawnCount; i++) {
        const Enemy *e = &enemies[i];
        CameraFocus candidate;
        if (!e->active || !e->health ||
            !cameraFocusEnemy((CameraVector){x,0,z}, (CameraVector){e->x,e->y,e->z}, e->y-2867, &candidate))
            continue;
        if (!found || candidate.distance < focus->distance) *focus = candidate;
        found = true;
    }
    return found;
}

ARM_CODE void enemyDraw(unsigned fog, unsigned color)
{
    RoomOrigin origin = roomOrigin();
    for (unsigned i = 0; i < spawnCount; i++) {
        const Enemy *e = &enemies[i];
        if (!e->active) continue;
        const Clip *clip = &clips[e->action];
        unsigned key = e->frame>>12;
        unsigned next = key < clip->last ? key+1 : clip->loop ? clip->first : key;
        ActorFrame pair = {
            actorKeyframe(&model, e->blend ? e->from : key),
            actorKeyframe(&model, e->blend ? clip->first : next),
            e->blend ? 4096-e->blend : e->frame&4095
        };
        ActorMatrix pose[Bones];
        ActorPosition positions[ActorVertexLimit];
        actorBuildPose(pose, &model.rig, pair, NULL);
        actorSkinVertices(positions, pose, model.vertices, model.vertexCount);
        glPushMatrix();
        glTranslatef32((e->x-origin.x)/2,-e->y/2,(origin.z-e->z)/2);
        glRotateYi(-e->yaw*8);
        GFX_TEX_FORMAT = ((TextureBankBytes+SharedActorTextureOffset)>>3) | (TEXTURE_SIZE_128<<20) |
                         (TEXTURE_SIZE_128<<23) | (GL_RGB16<<26) | GL_TEXTURE_COLOR0_TRANSPARENT;
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
        glColor(color);
        actorSubmitMesh(positions, model.corners, model.batches, model.batchCount, ActorFirstPalette, 3, 0);
        glPopMatrix(1);
    }
}
