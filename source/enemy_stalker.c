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
#include "enemy_internal.h"
#include "game_state.h"
#include "field_random.h"
#include "player.h"
#include "vram_layout.h"

enum { StalkerAmbush = 6 };
enum { StalkerType = 8, Bones = 16, TextureBytes = 8192, Frames = 507, MaxShapeKeys = 208 };
enum { PlayerHitRadius = 942, PlayerHitTop = -6553, SwipeHand = 6 };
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
               SwipeApproach, RearRecoil, Trip, FallForward, Down, Prone, DownHit, ProneHit,
               GetUp, GetUpProne, Dying, DyingProne, DeadProne } EnemyAction;
typedef struct {
    int x, y, z, yaw, speed, health, healthLimit, shock;
    int frame, from, blend, alert, lost, heading, drain, escape;
    EnemyAction action;
    uint8_t swipeOffset;
    int targetX, targetZ;
    bool vulnerable, cautious, active, turning, avoiding;
    CombatSwing swing;
} Enemy;
typedef struct { unsigned first, last, rate, blend; bool loop; } Clip;
static const Clip clips[] = {
    [Patrol] = {477,506,0,4,true}, [Pursuit] = {477,506,0,4,true},
    [Swipe] = {50,69,24,16,false}, [GrabStart] = {461,476,48,48,false},
    [HoldFront] = {83,95,13,32,true}, [HoldBack] = {70,82,13,32,true},
    [Release] = {96,106,8,16,false}, [Recoil] = {362,377,12,16,false}, [SwipeApproach] = {477,506,0,0,false},
    [RearRecoil] = {378,393,12,16,false}, [Trip] = {378,383,6,16,false},
    [Fall] = {395,406,15,16,false}, [FallForward] = {408,417,10,4,false},
    [Down] = {418,426,8,16,true}, [Prone] = {323,332,4,16,true},
    [DownHit] = {353,361,12,12,false}, [ProneHit] = {339,345,12,12,false},
    [GetUp] = {107,128,8,4,false}, [GetUpProne] = {129,157,8,4,false},
    [Dying] = {353,360,1,8,false}, [DyingProne] = {339,344,1,8,false},
    [Dead] = {360,361,0,16,false}, [DeadProne] = {344,345,0,16,false}
};
// AttackType_Stalker and AttackType_StalkerLegGrab in the USA 1.1 attack table.
static const CombatMelee swipe = {.rangeMin=2867, .rangeMax=3686, .damage=15,
                                  .first=62, .last=65, .size={819,819,0}, .slash=true};
static const CombatMelee grab = {.rangeMin=1228, .rangeMax=2457,
                                 .first=472, .last=477, .size={1638,1638,0}};
static ActorAsset model;
static ActorTextureRegion textureRegion;
static ActorCollisionKey *shapeKeys;
static const uint8_t *shapeIndices;
static Enemy enemies[EnemySlotLimit];
static EnemyVoice enemyVoices[EnemySlotLimit];
static AudioTone enemyTones[EnemyVoiceCount];
static uint8_t *enemySamples;
static uint32_t voiceRandom;

static unsigned roll(void)
{
    return fieldRandomNext(&enemyRandomState) >> 17;
}

static int approach(int value, int target, int step)
{
    int d = target-value;
    return value + (d < -step ? -step : d > step ? step : d);
}

static void stalkerUnload(void)
{
    actorReleaseAsset(&model);
    free(shapeKeys);
    shapeKeys = NULL;
    shapeIndices = NULL;
    audioFree(enemySamples);
    enemySamples = NULL;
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

static bool stalkerLoad(FILE *file, const EnemyEncounterHeader *header, const EnemyEncounter *encounter,
                        unsigned textureSlot)
{
    static const ActorAssetFormat format = {
        .boneCount = Bones, .rotationCount = 15, .translationCount = 1, .translationShift = 1,
        .frameCount = Frames, .frameBytes = 138, .textureWidth = 128, .textureHeight = 128, .paletteMask = 3
    };
    if (header->soundBytes > 128*1024 || !header->shapes || header->shapes > MaxShapeKeys)
        return false;
    for (unsigned i = 0; i < encounter->count; i++) {
        unsigned flags = encounter->spawns[i].flags;
        if (encounter->map == Map0S00) {
            if (flags != StalkerAmbush) return false;
        } else if (encounter->map < MapSchoolGround || encounter->map > MapOtherworldUpper ||
                   encounter->spawns[i].slot >= 16 || encounter->spawns[i].scripted ||
                   (flags != 0 && flags != 3 && flags != 7 && flags != 11)) return false;
    }
    ActorAsset loaded = {0};
    bool valid = actorReadAsset(file, &loaded, &format, header->vertices, header->batches, header->corners);
    uint16_t palettes[4*16];
    AudioTone tones[EnemyVoiceCount];
    uint8_t *texture = valid ? malloc(TextureBytes) : NULL;
    valid = texture && fread(palettes, sizeof palettes, 1, file) == 1 &&
            fread(texture, TextureBytes, 1, file) == 1;
    uint8_t *motion = valid ? playerReadEnemyDamage(file) : NULL;
    uint8_t *pcm = motion ? audioReadBank(file, tones, EnemyVoiceCount, header->soundBytes) : NULL;
    ActorCollisionKey *keys = pcm ? malloc(header->shapes*sizeof *keys + Frames) : NULL;
    uint8_t *indices = keys ? (uint8_t *)(keys+header->shapes) : NULL;
    ActorTextureRegion region;
    valid = keys && readShapes(file, keys, indices, header->shapes) && fgetc(file) == EOF && !ferror(file) &&
            uploadEnemyTexture(textureSlot, texture, TextureBytes, palettes, sizeof palettes, &region);
    free(texture);
    if (!valid) {
        actorReleaseAsset(&loaded);
        free(motion);
        free(pcm);
        free(keys);
        return false;
    }
    stalkerUnload();
    playerInstallEnemyDamage(motion);
    free(motion);
    model = loaded;
    textureRegion = region;
    shapeKeys = keys;
    shapeIndices = indices;
    enemySamples = pcm;
    memcpy(enemyTones, tones, sizeof tones);
    memset(enemies, 0, sizeof enemies);
    memset(enemyVoices, 0, sizeof enemyVoices);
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

static void stalkerSoundTick(unsigned i, int playerX, int playerZ, const CameraPose *view, int dt)
{
    EnemyVoice *voice = &enemyVoices[i];
    if (!voice->priority) return;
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
    enemyMoveBody(&stalkerSpecies, e-enemies, &body, (sinLerp(e->yaw*8)*distance)>>12,
                  (cosLerp(e->yaw*8)*distance)>>12);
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
    if (e->action == Dying || e->action == DyingProne) rate += 2048; // 1.5 keys/s.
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
        e->yaw = approach(e->yaw, e->yaw+enemyAngleDelta(heading, e->yaw), change)&4095;
}

// Stalker_Control_4, func_8006FD90 and func_80070360. Step 7 can hear
// Harry, but stays on its shorter patrol until close contact or damage.
static void patrol(Enemy *e, MapOverlay map, CombatPoint player, int bearing, int dt, bool ambush)
{
    unsigned self = e-enemies;
    CombatPoint from = {e->x,e->y,e->z};
    int distance = enemyDistanceQ6(player.x-e->x,player.z-e->z);
    bool normal = map == MapSchoolGround || map == MapSchoolUpper;
    bool dark = lightingDark(), flashlight = !dark && lightingAllowsFlashlight();
    int cone = 4096-2*abs(enemyAngleDelta(bearing,e->yaw));
    int threshold, range;
    if (dark) {
        threshold = normal ? 4096 : 4915;
        range = 1638+((1638*((cone*cone)>>12))>>12);
    } else if (flashlight) {
        threshold = normal ? 18432 : 24576;
        range = normal ? 49152 : 65536;
    } else {
        threshold = 22528;
        range = 30720+((30720*cone)>>12);
    }
    bool detected = ((3276*playerNoise())>>12) > (distance>>8);
    if (!detected && distance <= range) {
        CombatPoint eye = from, target = player;
        if (flashlight) eye.y = target.y = player.y+PlayerHitTop;
        else {
            int aim = enemyShapeKey(e).aimY;
            eye.y += aim;
            target.y += 2*aim-4505;
        }
        detected = !collisionBlocksLine(eye,target);
    }

    e->speed = approach(e->speed,e->cautious ? 1433 : 2867,dt/2);
    int x = e->x-e->targetX, z = e->z-e->targetZ;
    int extent = abs(x) > abs(z) ? abs(x) : abs(z);
    if (!e->turning && !e->avoiding &&
        (!(roll()&511) || extent > 16384 || (!(roll()&127) && (int)(roll()&4095) < extent/4))) {
        int radius = e->cautious ? 2048 : 16384;
        int dx = (int)(roll()&(2*radius-1))-radius-x;
        int dz = (int)(roll()&(2*radius-1))-radius-z;
        e->heading = combatDirection(dx,dz);
        e->turning = true;
    }
    if (!e->avoiding && enemyPathBlocked(self,player,from,enemyAhead(from,e->yaw,4096))) {
        e->heading = enemyAvoid(self,player,from,e->yaw,14336);
        if (e->heading == 4096) e->heading = e->yaw+2048;
        e->avoiding = true;
    }
    int delta = enemyAngleDelta(e->heading,e->yaw);
    if (abs(delta) > dt/16+1) e->yaw = (e->yaw+(delta > 0 ? dt/8 : -(dt/8)))&4095;
    else e->turning = e->avoiding = false;

    if (e->cautious) {
        if (!(roll()&1023)) e->turning = false;
        if (!(roll()&1023)) e->avoiding = false;
        CombatPoint feet = {player.x,e->y-409,player.z};
        if (distance < 8192 && distance < threshold && !collisionBlocksLine(from,feet)) {
            e->alert = 20480;
            e->cautious = false;
            e->active = true;
        }
    }
    EnemyVoice *voice = &enemyVoices[self];
    if (e->active && (voice->heard || detected)) {
        if (detected) {
            e->targetX = player.x;
            e->targetZ = player.z;
            notice(e,true,dt);
        }
        if ((!(roll()&15) && e->alert > 4096 && ambush) ||
            (!(roll()&15) && e->alert > 10240) || (!(roll()&31) && distance > threshold/2)) {
            e->action = Pursuit;
            e->lost = 0;
            e->turning = e->avoiding = false;
        } else e->alert += dt;
    }
    if (!detected && voice->heard) {
        notice(e,false,dt);
        if (!(roll()&4095)) voice->heard = false;
    }
}

static void pursue(Enemy *e, const EnemySpawn *s, int dx, int dz, int heading, int distance,
                     bool visible, int dt, bool canAttack, bool grabInProgress)
{
    int angle = abs(enemyAngleDelta(heading, e->yaw));
    bool aggressive = s->flags == StalkerAmbush;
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
        bool swipe = grabInProgress || (aggressive ? (roll()&1) != 0 :
                                        ((roll()&3) != 0) == (s->flags == 11));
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

static void finishFall(Enemy *e, const EnemyEncounter *encounter, unsigned index)
{
    start(e, e->action == Prone ? DyingProne : Dying);
    // Original Hard saves keep a defeated enemy alive about 30% of the time.
    if (gameDifficulty() == DifficultyHard) {
        unsigned r = roll();
        if ((((r*2)^r)>>3 & 4095) < 1228) return;
    }
    enemyRecordDefeat(encounter, index);
}

// Stalker_Update uses a regenerating health pool with a permanent loss
// of one quarter of each hit, and a separate, rapidly decaying stagger sum.
static int downThreshold(void)
{
    return (gameDifficulty() == DifficultyHard ? 180 : 100)*4096;
}

static void recoverHealth(Enemy *e, int dt)
{
    e->shock = approach(e->shock, 0, 20*dt);
    if (!e->health) return;
    int rate = 3*(gameDifficulty()-DifficultyEasy);
    e->health += dt*rate;
    if (e->health > e->healthLimit) e->health = e->healthLimit;
}

// Stalker_Control_8/9 move the actor root as well as the animated body.
static int floorMotion(const Enemy *e, int dt)
{
    int key = e->frame >> 12;
    if (e->blend) return e->action == Fall ? -(614*16*dt >> 12) : 0;
    if (e->action == Fall && key <= 402) return -(15*dt/8);
    if (e->action == FallForward && key <= 412) return dt;
    if (e->action == GetUp && key >= 110 && key < 124) {
        int amount = key < 121 ? 1228 : 409;
        return amount*8*dt / ((key < 117 ? 7 : 4)*4096);
    }
    return 0;
}

static void tickDown(Enemy *e, const EnemyEncounter *encounter, unsigned index, int dt)
{
    bool ended = advance(e, dt);
    switch (e->action) {
    case Trip:
        if (ended) start(e, FallForward);
        break;
    case Fall:
    case DownHit:
    case FallForward:
    case ProneHit:
        if (ended) start(e, e->action == Fall || e->action == DownHit ? Down : Prone);
        break;
    case Down:
    case Prone:
        if (!e->health) finishFall(e, encounter, index);
        else if (e->health > downThreshold() && !e->blend && !(roll() & 7)) {
            e->vulnerable = false;
            start(e, e->action == Down ? GetUp : GetUpProne);
        }
        break;
    case GetUp:
    case GetUpProne:
        if (ended) start(e, Patrol);
        break;
    case Dying:
    case DyingProne:
        if (ended) start(e, e->action == Dying ? Dead : DeadProne);
        break;
    default: break;
    }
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
                       collisionBlocksLine, &enemyRandomState).stagger;
}

static CombatContact attack(Enemy *e, const EnemyEncounter *encounter, unsigned index, int x, int z, int playerYaw, int distance,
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
        if (!e->blend && key >= grab.first && alive && !enemyGrabbed() &&
            grabContact(e, x, z) && enemyClaimGrab(encounter, index)) {
            int facing = (e->yaw-playerYaw)&4095;
            bool behind = facing < 1024 || facing >= 3072;
            start(e, behind ? HoldBack : HoldFront);
            e->drain = 4096;
            e->escape = 0;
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
            enemyReleaseGrab(encounter, index);
            start(e, Release);
        } else {
            e->drain += dt;
            if (e->drain > 6144) {
                hit.damage = 12*4096*(85+(int)(roll()%32))/100;
                e->drain = roll()%2048;
            }
        }
        advance(e, dt);
    } else if (e->action == Release || e->action == Recoil || e->action == RearRecoil) {
        if (advance(e, dt)) start(e, Patrol);
    } else {
        tickDown(e, encounter, index, dt);
    }
    return hit;
}

static bool stalkerGrabPending(unsigned index) { return enemies[index].action == GrabStart; }
static bool stalkerGrabFromBehind(unsigned index) { return enemies[index].action == HoldBack; }

static int stalkerGrabFacing(unsigned index, int playerYaw)
{
    int heading = enemies[index].yaw+(stalkerGrabFromBehind(index) ? 0 : 2048);
    return approach(playerYaw, playerYaw+enemyAngleDelta(heading, playerYaw), 128)&4095;
}

static void stalkerSpawn(unsigned index, const EnemySpawn *s)
{
    int health = (gameDifficulty() == DifficultyHard ? 600 : 350)*4096;
    enemies[index] = (Enemy){.x=s->x, .z=s->z, .yaw=s->yaw, .targetX=s->x, .targetZ=s->z,
                            .active=s->flags != 7, .cautious=s->flags == 7,
                            .alert=s->flags == 7 ? 0 : s->flags == StalkerAmbush ? 4096 : 10240,
                            .y=collisionFloor(s->x,s->z).height, .frame=477*4096,
                            .action=s->flags == StalkerAmbush ? Pursuit : Patrol,
                            .health=health, .healthLimit=health};
}

static CombatContact stalkerTick(const EnemyEncounter *encounter, unsigned index,
                                 const EnemyPlayer *player, bool grabInProgress)
{
    Enemy *e = &enemies[index];
    CombatContact hit = {0};
    if (e->action == Dead || e->action == DeadProne) {
        advance(e, player->dt);
        return hit;
    }
    int *x = player->x, *z = player->z;
    int dt = player->dt;
    recoverHealth(e, dt);
    int offset = floorMotion(e, dt);
    int dx = *x-e->x, dz = *z-e->z;
    int distance = enemyDistance(dx, dz);
    int heading = distance ? combatDirection(dx, dz) : e->yaw;
    if (e->action <= Pursuit) {
        int playerY = collisionFloor(*x,*z).height;
        const EnemySpawn *spawn = &encounter->slots[index].spawn;
        if (e->action == Patrol) {
            patrol(e,encounter->map,(CombatPoint){*x,playerY,*z},heading,dt,spawn->flags == StalkerAmbush);
        } else {
            // Trace sight at Harry's top extent.
            int sightY = playerY+PlayerHitTop;
            bool visible = distance < 15*4096 &&
                           !collisionBlocksLine((CombatPoint){e->x,sightY,e->z}, (CombatPoint){*x,sightY,*z});
            int range = 30720 + 15*(2048-abs(enemyAngleDelta(heading, e->yaw)));
            bool noticed = visible && (spawn->flags == StalkerAmbush || distance <= range || distance < 4096);
            notice(e, noticed, dt);
            bool canAttack = player->targetable && abs(playerY-e->y) <= 1228;
            pursue(e, spawn, dx, dz, heading, distance, noticed, dt,
                     canAttack && visible, grabInProgress);
        }
        advance(e, dt);
    } else {
        hit = attack(e, encounter, index, *x, *z, player->yaw, distance, heading,
                     player->struggle, player->targetable, dt);
    }
    // A body on the ground no longer participates in separation after
    // the lethal hit. Finish any fall already in progress at its own speed.
    if (!e->health && !offset) return hit;
    CombatCylinder body = move(e, offset+((e->speed*dt)>>12));
    int swipeTime = e->frame-e->swipeOffset*4096;
    // The blade is only published on keys 60 through 65, even with a later attack clock.
    if (e->action == Swipe && player->targetable && !e->blend && !e->swing.finished &&
        swipeTime >= swipe.first*4096 && e->frame < 66*4096) {
        CombatCylinder target = playerHitShape(*x,*z);
        hit = combatMelee(&swipe, &e->swing, swipeTime, swipeAim(e), &target,
                          collisionBlocksLine, &enemyRandomState);
    }
    if (e->health > 0) enemySeparatePlayer(player,body);
    return hit;
}

static CombatCylinder stalkerBodyShape(unsigned index)
{
    const Enemy *e = &enemies[index];
    return e->health ? enemyShape(e).body : (CombatCylinder){0};
}

static CombatCylinder stalkerHitShape(unsigned index)
{
    const Enemy *e = &enemies[index];
    return e->health ? enemyShape(e).hit : (CombatCylinder){0};
}

static void stalkerTakeDamage(unsigned index, int damage, CombatPoint source, CombatPoint impulse)
{
    (void)impulse;
    Enemy *e = &enemies[index];
    if (!e->health) return;
    e->active = true;
    enemyVoices[index].heard = true;
    queueVoice(e, PainVoice);
    e->health = combatRemainingHealth(e->health, damage);
    e->healthLimit = combatRemainingHealth(e->healthLimit, damage/4);
    e->shock += damage;
    static const int stagger[] = {35,50,100};
    int limit = stagger[gameDifficulty()-DifficultyEasy]*4096;
    bool low = e->health <= downThreshold();
    if (e->shock < limit && !low) {
        // damageEnemy releases the shared grab even on a light hit.
        if (e->action == HoldFront || e->action == HoldBack) start(e, Release);
        return;
    }
    e->shock = e->speed = 0;
    if (e->action == Down || e->action == Prone) {
        start(e, e->action == Down ? DownHit : ProneHit);
    } else if (e->action != Fall && e->action != Trip && e->action != FallForward &&
               e->action != DownHit && e->action != ProneHit) {
        int heading = combatDirection(source.x-e->x, source.z-e->z);
        bool rear = abs(enemyAngleDelta(heading, e->yaw)) >= 682;
        if (e->action == GetUp || e->action == GetUpProne)
            start(e, e->action == GetUp ? DownHit : ProneHit);
        else if (low) start(e, rear ? Trip : Fall);
        else start(e, rear ? RearRecoil : Recoil);
    }
    if (e->health < downThreshold()) e->vulnerable = true;
}

static int stalkerAimHeight(unsigned index)
{
    const Enemy *e = &enemies[index];
    return e->y+enemyShapeKey(e).aimY;
}

static EnemyLocation stalkerLocation(unsigned index)
{
    const Enemy *e = &enemies[index];
    return (EnemyLocation){.position = {e->x, e->y, e->z}, .watchY = e->y-2867,
                           .alive = e->health > 0, .corpse = e->action == Dead || e->action == DeadProne,
                           .yaw = e->yaw, .finishRadius = e->health && e->vulnerable ? 3481 : 0};
}

static void stalkerDeactivate(unsigned index)
{
    audioStop(enemyVoices[index].handle);
    enemyVoices[index] = (EnemyVoice){0};
}

static ARM_CODE void stalkerDraw(unsigned index, RoomOrigin origin, unsigned fog, unsigned color)
{
    const Enemy *e = &enemies[index];
    ActorMatrix pose[Bones];
    ActorPosition positions[ActorVertexLimit];
    actorBuildPose(pose, &model.rig, enemyPose(e), NULL);
    actorSkinVertices(positions, pose, model.vertices, model.vertexCount);
    glPushMatrix();
    glTranslatef32((e->x-origin.x)/2,-e->y/2,(origin.z-e->z)/2);
    glRotateYi(-e->yaw*8);
    GFX_TEX_FORMAT = (textureRegion.offset>>3) | (TEXTURE_SIZE_128<<20) |
                     (TEXTURE_SIZE_128<<23) | (GL_RGB16<<26) | GL_TEXTURE_COLOR0_TRANSPARENT;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    glColor(color);
    actorSubmitMesh(positions, model.corners, model.batches, model.batchCount, textureRegion.firstPalette, 3, 0);
    glPopMatrix(1);
}

const EnemySpecies stalkerSpecies = {
    .type = StalkerType, .load = stalkerLoad, .unload = stalkerUnload, .spawn = stalkerSpawn,
    .tick = stalkerTick, .bodyShape = stalkerBodyShape,
    .soundTick = stalkerSoundTick, .hitShape = stalkerHitShape, .takeDamage = stalkerTakeDamage,
    .location = stalkerLocation, .aimHeight = stalkerAimHeight, .deactivate = stalkerDeactivate,
    .draw = stalkerDraw, .grabPending = stalkerGrabPending, .grabFromBehind = stalkerGrabFromBehind,
    .grabFacing = stalkerGrabFacing, .prepareSpawn = schoolGreySpawn
};
