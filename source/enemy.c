// SPDX-License-Identifier: GPL-3.0-only
// Grey Child movement and attacks adapted from the original Stalker controls.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "actor_asset.h"
#include "actor_collision.h"
#include "audio.h"
#include "audio_spatial.h"
#include "collision.h"
#include "enemy.h"
#include "game_state.h"
#include "player.h"
#include "vram_layout.h"

enum { MaxEnemies = 6, GreyChild = 8, Bones = 16, TextureBytes = 8192, Frames = 507, MaxShapeKeys = 128 };
enum { PlayerRadius = 1228, PlayerHitRadius = 942, PlayerHitTop = -6553, SwipeHand = 6 };
typedef enum { AlertVoice, SwipeVoice, PainVoice, GrabVoice, EnemyVoiceCount } VoiceCue;
typedef struct {
    int time, handle, quiet;
    unsigned priority;
    VoiceCue cue;
    bool heard, played;
} EnemyVoice;
typedef struct { int start, end, jitter; unsigned priority; } VoiceTiming;
static const VoiceTiming voiceTimings[EnemyVoiceCount] = {
    [AlertVoice] = {2048, 2048, 1228, 2},
    [SwipeVoice] = {2457, 11468, 1228, 2},
    [PainVoice] = {819, 7372, 819, 3},
    [GrabVoice] = {819, 12288, 1228, 2}
};
typedef enum { Patrol, Pursuit, Swipe, GrabStart, HoldFront, HoldBack, Release, Recoil, Fall, Dead,
               SwipeApproach } EnemyAction;
typedef struct { int32_t x, z; uint16_t yaw; uint8_t slot, flags; int8_t difficulty; uint8_t pad[3]; } Spawn;
typedef struct {
    int x, y, z, yaw, speed, health;
    int frame, from, blend, alert, lost, heading, drain, escape;
    EnemyAction action;
    bool active;
    uint8_t swipeOffset;
    CombatSwing swing;
} Enemy;
typedef struct { unsigned first, last, rate, blend; bool loop; } Clip;
static const Clip clips[] = {
    [Patrol] = {477,506,0,4,true}, [Pursuit] = {477,506,0,4,true},
    [Swipe] = {50,69,24,16,false}, [GrabStart] = {461,476,48,48,false},
    [HoldFront] = {83,95,13,32,true}, [HoldBack] = {70,82,13,32,true},
    [Release] = {96,106,8,16,false}, [Recoil] = {362,377,12,16,false}, [SwipeApproach] = {477,506,0,0,false},
    [Fall] = {395,406,15,16,false}, [Dead] = {360,361,0,16,false}
};
// AttackType_Stalker and AttackType_StalkerLegGrab in the USA 1.1 attack table.
static const CombatMelee swipe = {.rangeMin=2867, .rangeMax=3686, .damage=15,
                                  .first=62, .last=65, .size={819,819,0}, .slash=true};
static const CombatMelee grab = {.rangeMin=1228, .rangeMax=2457,
                                 .first=472, .last=477, .size={1638,1638,0}};
static ActorAsset model;
static ActorCollisionKey *shapeKeys;
static const uint8_t *shapeIndices;
static Spawn spawns[MaxEnemies];
static Enemy enemies[MaxEnemies];
static EnemyVoice enemyVoices[MaxEnemies];
static AudioTone enemyTones[EnemyVoiceCount];
static uint8_t *enemySamples;
static unsigned spawnCount;
static MapOverlay overlay;
static int grabbed = -1;
static uint32_t randomState, voiceRandom;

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
    free(shapeKeys);
    shapeKeys = NULL;
    shapeIndices = NULL;
    audioFree(enemySamples);
    enemySamples = NULL;
    spawnCount = 0;
    grabbed = -1;
}

static bool readShapes(FILE *file, ActorCollisionKey *keys, uint8_t *indices, unsigned count)
{
    if (fread(keys, sizeof *keys, count, file) != count || fread(indices, 1, Frames, file) != Frames)
        return false;
    for (unsigned i = 0; i < count; i++) {
        const ActorCollisionKey *key = &keys[i];
        if (key->topY > key->bodyBottomY || key->topY > key->hitBottomY ||
            key->bodyRadius <= 0 || key->bodyRadius > 4096 || key->hitRadius < 0 || key->hitRadius > 4096)
            return false;
    }
    for (unsigned clip = 0; clip < sizeof clips/sizeof clips[0]; clip++)
        for (unsigned frame = clips[clip].first; frame <= clips[clip].last; frame++)
            if (indices[frame] >= count) return false;
    return true;
}

bool enemyLoad(FILE *file, MapOverlay map)
{
    struct {
        char magic[4];
        uint16_t vertices, batches;
        uint32_t corners;
        uint16_t count;
        uint8_t map, type;
        uint32_t soundBytes;
        uint16_t shapes, reserved;
    } h;
    static const ActorAssetFormat format = {
        .boneCount = Bones, .rotationCount = 15, .translationCount = 1, .translationShift = 1,
        .frameCount = Frames, .frameBytes = 138, .textureWidth = 128, .textureHeight = 128, .paletteMask = 3
    };
    _Static_assert(sizeof h == 24, "enemy encounter header");
    Spawn loadedSpawns[MaxEnemies];
    ActorAsset loaded = {0};
    bool valid = fread(&h, sizeof h, 1, file) == 1 && !memcmp(h.magic, "SHEF", 4) &&
                 h.map == map && h.type == GreyChild && h.count && h.count <= MaxEnemies &&
                 h.soundBytes <= 128*1024 && h.shapes && h.shapes <= MaxShapeKeys && !h.reserved &&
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
    AudioTone tones[EnemyVoiceCount];
    uint8_t *texture = valid ? malloc(TextureBytes) : NULL;
    valid = texture && fread(palettes, sizeof palettes, 1, file) == 1 &&
            fread(texture, TextureBytes, 1, file) == 1 && playerLoadEnemyDamage(file);
    uint8_t *pcm = valid ? audioReadBank(file, tones, EnemyVoiceCount, h.soundBytes) : NULL;
    ActorCollisionKey *keys = pcm ? malloc(h.shapes*sizeof *keys + Frames) : NULL;
    uint8_t *indices = keys ? (uint8_t *)(keys+h.shapes) : NULL;
    valid = keys && readShapes(file, keys, indices, h.shapes) && fgetc(file) == EOF && !ferror(file) &&
            uploadTextureBankD(SharedActorTextureOffset, texture, TextureBytes,
                               ActorFirstPalette, palettes, sizeof palettes);
    free(texture);
    if (!valid) {
        actorReleaseAsset(&loaded);
        free(pcm);
        free(keys);
        return false;
    }
    enemyUnload();
    model = loaded;
    shapeKeys = keys;
    shapeIndices = indices;
    overlay = map;
    spawnCount = h.count;
    enemySamples = pcm;
    memcpy(enemyTones, tones, sizeof tones);
    memcpy(spawns, loadedSpawns, h.count*sizeof(Spawn));
    memset(enemies, 0, sizeof enemies);
    memset(enemyVoices, 0, sizeof enemyVoices);
    randomState = 0x1624eu;
    voiceRandom = 0x1624eu;
    return true;
}

static unsigned voiceRoll(void)
{
    voiceRandom = voiceRandom*1664525u+1013904223u;
    return voiceRandom>>17;
}

static void queueVoice(Enemy *e, VoiceCue cue)
{
    EnemyVoice *voice = &enemyVoices[e-enemies];
    const VoiceTiming *timing = &voiceTimings[cue];
    if (voice->priority >= timing->priority) return;
    audioStop(voice->handle);
    voice->handle = 0;
    voice->cue = cue;
    voice->priority = timing->priority;
    voice->time = voiceRoll()%timing->jitter;
    voice->played = false;
}

static void notice(Enemy *e, bool visible, int dt)
{
    EnemyVoice *voice = &enemyVoices[e-enemies];
    if (visible) {
        if (!voice->heard) queueVoice(e, AlertVoice);
        voice->heard = true;
        voice->quiet = 0;
    } else if (voice->heard) {
        voice->quiet += dt;
        if (voice->quiet > 4915) voice->heard = false;
    }
}

void enemySoundTick(int playerX, int playerZ, const CameraPose *view, int dt)
{
    for (unsigned i = 0; i < spawnCount; i++) {
        EnemyVoice *voice = &enemyVoices[i];
        if (!voice->priority) continue;
        const VoiceTiming *timing = &voiceTimings[voice->cue];
        voice->time += dt;
        if (!voice->played && voice->time > timing->start) {
            voice->played = true;
            voice->time += 4096;
            const Enemy *e = &enemies[i];
            const AudioTone *tone = &enemyTones[voice->cue];
            if (voice->cue != AlertVoice || (voiceRoll()&7)) {
                CameraVector player = {playerX, collisionFloor(playerX, playerZ).height, playerZ};
                SpatialMix mix = audioSpatialMix(view, player, (CameraVector){e->x,e->y,e->z}, tone->volume, 128);
                if (mix.volume)
                    voice->handle = audioPlayOwned(enemySamples, enemySamples+tone->offset, tone->bytes,
                                                   tone->rate, mix.volume, mix.pan, false, 0);
            }
        }
        if (voice->time > timing->end) voice->priority = 0;
    }
}

static void start(Enemy *e, EnemyAction action)
{
    e->from = e->frame >> 12;
    e->action = action;
    e->frame = clips[action].first*4096;
    e->blend = 4096;
    e->swing = (CombatSwing){0};
    e->swipeOffset = 0;
}

static void startSwipe(Enemy *e)
{
    int stride = e->frame>>12;
    if (stride >= 493 && stride <= 504) {
        // StalkerAnim_37 finishes the stride before blending to the slash.
        e->action = SwipeApproach;
        return;
    }
    // StalkerAnim_7 changes both the blend destination and the attack clock.
    static const uint8_t entry[] = {0,1,1,1,1,2,2,2,2,2,2,3,3,3,4,4};
    start(e, Swipe);
    if (stride >= 477 && stride <= 492) {
        e->swipeOffset = entry[stride-477];
        e->frame += e->swipeOffset*4096;
    }
}

static unsigned enemyFrame(const Enemy *e, unsigned *first, unsigned *next)
{
    const Clip *clip = &clips[e->action];
    if (e->blend) {
        *first = e->from;
        *next = e->frame>>12;
        return 4096-e->blend;
    }
    *first = e->frame>>12;
    *next = *first < clip->last ? *first+1 : clip->loop ? clip->first : *first;
    return e->frame&4095;
}

static ActorFrame enemyPose(const Enemy *e)
{
    unsigned first, next;
    unsigned fraction = enemyFrame(e, &first, &next);
    return (ActorFrame){actorKeyframe(&model, first), actorKeyframe(&model, next), fraction};
}

static ActorCollisionKey enemyShapeKey(const Enemy *e)
{
    unsigned first, next;
    unsigned fraction = enemyFrame(e, &first, &next);
    return actorCollisionBlend(&shapeKeys[shapeIndices[first]], &shapeKeys[shapeIndices[next]], fraction);
}

static ActorCollision enemyShape(const Enemy *e)
{
    ActorCollisionKey key = enemyShapeKey(e);
    return actorCollisionWorld(&key, (CombatPoint){e->x,e->y,e->z}, e->yaw);
}

static CombatCylinder move(Enemy *e, int distance)
{
    CombatCylinder body = enemyShape(e).body;
    int dx = body.x-e->x, dz = body.z-e->z;
    collisionMoveActor(&body.x, &body.z, (sinLerp(e->yaw*8)*distance)>>12,
                       (cosLerp(e->yaw*8)*distance)>>12, e->y, body.radius);
    e->x = body.x-dx;
    e->z = body.z-dz;
    int y = collisionFloor(e->x, e->z).height;
    body.topY += y-e->y;
    body.bottomY += y-e->y;
    e->y = y;
    return body;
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
    if (e->action == SwipeApproach) rate = ((speed > 6144 ? speed : 6144)*125624LL)>>12;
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
            startSwipe(e);
            queueVoice(e, SwipeVoice);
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

static CombatCylinder playerHitShape(int x, int z)
{
    int y = collisionFloor(x,z).height;
    return (CombatCylinder){x,z,y+PlayerHitTop,y,PlayerHitRadius};
}

static CombatAim swipeAim(const Enemy *e)
{
    // The original blade aims at a Q8 point attached to the hand bone.
    static const int16_t blade[3] = {-5,33,37};
    int sine = sinLerp(e->yaw*8), cosine = cosLerp(e->yaw*8);
    ActorMatrix root = {.r = {{cosine,0,sine}, {0,4096,0}, {-sine,0,cosine}},
                         .t = {e->x>>4,e->y>>4,e->z>>4}};
    ActorMatrix pose[SwipeHand+1];
    ActorRig rig = model.rig;
    rig.boneCount = SwipeHand+1;
    actorBuildPoseFrom(pose, &rig, enemyPose(e), NULL, &root);
    const ActorMatrix *hand = &pose[SwipeHand];
    CombatPoint tip = {16*(hand->t[0]+actorDot(hand->r[0], blade)),
                       16*(hand->t[1]+actorDot(hand->r[1], blade)),
                       16*(hand->t[2]+actorDot(hand->r[2], blade))};
    return combatAimAt((CombatPoint){e->x,e->y-2867,e->z}, tip);
}

static bool grabContact(Enemy *e, int x, int z)
{
    CombatCylinder target = playerHitShape(x,z);
    CombatAim aim = {{e->x,e->y+enemyShapeKey(e).aimY,e->z},e->yaw,1024};
    return combatMelee(&grab, &e->swing, e->frame, aim, &target,
                       collisionBlocksLine, &randomState).stagger;
}

static CombatContact attack(Enemy *e, unsigned index, int x, int z, int playerYaw, int distance,
                            int heading, bool struggle, bool alive, int dt)
{
    CombatContact hit = {0};
    int key = e->frame>>12;
    if (e->action == SwipeApproach) {
        e->speed = approach(e->speed, 0, 6*dt);
        if (advance(e, dt)) start(e, Swipe);
    } else if (e->action == Swipe) {
        if (key < swipe.first) {
            turn(e, heading, dt/12, 6);
            int target = distance > swipe.rangeMax ? 2867 : distance < swipe.rangeMin ? -2867 : 0;
            e->speed = approach(e->speed, target, dt*(target ? 1 : 6));
        } else e->speed = key < swipe.last ? 0 : approach(e->speed, 0, 6*dt);
        if (advance(e, dt)) start(e, Patrol);
    } else if (e->action == GrabStart) {
        turn(e, heading, dt/8, 3);
        e->speed = approach(e->speed, 0, 3*dt/2);
        if (!e->blend && key >= grab.first && alive && grabbed < 0 && grabContact(e, x, z)) {
            int facing = (e->yaw-playerYaw)&4095;
            bool behind = facing < 1024 || facing >= 3072;
            start(e, behind ? HoldBack : HoldFront);
            e->drain = 4096;
            e->escape = 0;
            grabbed = index;
            queueVoice(e, GrabVoice);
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
        CombatContact hit = {0};
        if (e->action <= Pursuit) {
            bool visible = distance < 15*4096 && !collisionBlocksLine(e->x,e->z,*x,*z);
            int range = 30720 + 15*(2048-abs(angleDelta(heading, e->yaw)));
            bool noticed = visible && (distance <= range || distance < 4096);
            notice(e, noticed, dt);
            bool canAttack = health > 0 && abs(collisionFloor(*x,*z).height-e->y) <= 1228;
            navigate(e, s, dx, dz, heading, distance, noticed, dt, canAttack && visible, grabInProgress);
            grabInProgress |= e->action == GrabStart;
            advance(e, dt);
        } else {
            hit = attack(e, i, *x, *z, yaw, distance, heading, struggle, health > 0, dt);
        }
        CombatCylinder body = move(e, (e->speed*dt)>>12);
        int swipeTime = e->frame-e->swipeOffset*4096;
        // The blade is only published on keys 60 through 65, even with a later attack clock.
        if (e->action == Swipe && health > 0 && !e->blend && !e->swing.finished &&
            swipeTime >= swipe.first*4096 && e->frame < 66*4096) {
            CombatCylinder target = playerHitShape(*x,*z);
            hit = combatMelee(&swipe, &e->swing, swipeTime, swipeAim(e), &target,
                              collisionBlocksLine, &randomState);
        }
        result.damage += hit.damage;
        if (hit.stagger) {
            result.stagger = true;
            result.pushYaw = hit.pushYaw;
        }
        if (!enemyGrabbed() && e->health > 0) {
            int radius = body.radius+PlayerRadius;
            dx = *x-body.x;
            dz = *z-body.z;
            if (abs(dx) >= radius || abs(dz) >= radius) continue;
            distance = distanceTo(dx,dz);
            int playerY = collisionFloor(*x,*z).height;
            if (distance > 0 && distance < radius && playerY >= body.topY && playerY-6963 <= body.bottomY)
                collisionMove(x, z, dx*(radius-distance)/distance, dz*(radius-distance)/distance,
                              playerY);
        }
    }
    return result;
}

void enemyShot(const CombatFirearm *firearm, int x, int z, int yaw)
{
    Enemy *best = NULL;
    CombatCylinder cylinder = {0};
    int closest = firearm->range+4096;
    for (unsigned i = 0; i < spawnCount; i++) {
        Enemy *e = &enemies[i];
        if (!e->active || !e->health) continue;
        CombatCylinder target = enemyShape(e).hit;
        int dx = target.x-x, dz = target.z-z;
        if (!target.radius || abs(dx) > closest || abs(dz) > closest) continue;
        int distance = distanceTo(dx,dz);
        if (distance < closest && distance <= firearm->range+target.radius &&
            abs(angleDelta(combatDirection(dx,dz),yaw)) <= firearm->aimAngle &&
            !collisionBlocksLine(x,z,target.x,target.z)) {
            best = e;
            cylinder = target;
            closest = distance;
        }
    }
    if (!best) return;
    int damage = combatFire(firearm, (CombatPoint){x, collisionFloor(x,z).height, z}, yaw,
                            &cylinder, collisionBlocksLine, &randomState);
    if (!damage) return;
    queueVoice(best, PainVoice);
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
        ActorMatrix pose[Bones];
        ActorPosition positions[ActorVertexLimit];
        actorBuildPose(pose, &model.rig, enemyPose(e), NULL);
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
