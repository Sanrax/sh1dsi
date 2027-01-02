// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include <string.h>
#include "collision.h"
#include "enemy_internal.h"
#include "game_state.h"
#include "player.h"
#include "vram_layout.h"

_Static_assert(sizeof(EnemySpawn) == 16, "enemy spawn record");
_Static_assert(sizeof(EnemyEncounterHeader) == 24, "enemy encounter header");

typedef struct {
    EnemyEncounter *encounter;
    unsigned index;
} EnemySlotRef;

static EnemyEncounter encounters[EnemyTextureSlots];
static EnemySlotRef actors[EnemySlotLimit];
static CombatSwing swings[EnemySlotLimit];
// Files group records by species. The overlay mask and spawn scan use the
// original slot number, independent of the first free live NPC index.
static EnemySpawn records[EnemySpawnLimit];
static struct { uint8_t species, offset; } bySlot[EnemySpawnLimit];
static uint32_t pending;
static unsigned liveLimit;
static struct {
    const EnemyEncounter *encounter;
    unsigned index;
} grabOwner;
static unsigned encounterCount, actorCount, yielding;
static int gunTarget = -1, attackTarget = -1;
static CombatAim attackAim;
static int observerX, observerZ;
uint32_t enemyRandomState;

static EnemySlot *enemySlot(EnemySlotRef ref)
{
    return &ref.encounter->slots[ref.index];
}

void enemyUnload(void)
{
    enemyDropTarget();
    grabOwner.encounter = NULL;
    actorCount = yielding = 0;
    pending = 0;
    while (encounterCount) encounters[--encounterCount].species->unload();
}

// SHEG shares the species resources after a sequence of counted spawn
// tables. Only the selected table occupies the 32-slot overlay pool.
static bool readEncounter(FILE *file, MapOverlay map, unsigned group, EnemyEncounterHeader *header,
                          EnemyEncounter *encounter, unsigned *total, uint32_t *used)
{
    if (!file || fread(header, sizeof *header, 1, file) != 1 || header->map != map ||
        header->reserved || !header->count || header->count > EnemySpawnLimit)
        return false;
    bool grouped = !memcmp(header->magic, "SHEG", 4);
    if (!grouped && memcmp(header->magic, "SHEF", 4)) return false;
    unsigned groups = grouped ? header->count : 1;
    if (group >= groups) return false;
    const EnemySpecies *species = enemySpeciesForType(header->type,grouped);
    if (!species || !species->load || !species->unload || !species->spawn || !species->tick ||
        !species->bodyShape || !species->hitShape || !species->takeDamage || !species->location || !species->draw)
        return false;
    *encounter = (EnemyEncounter){.species = species, .map = map, .spawns = records + *total};
    for (unsigned i = 0; i < groups; i++) {
        uint16_t count = header->count;
        if (grouped && (fread(&count, sizeof count, 1, file) != 1 || !count || count > EnemySpawnLimit))
            return false;
        if (i != group) {
            if (fseek(file, count*sizeof(EnemySpawn), SEEK_CUR)) return false;
            continue;
        }
        if (count > EnemySpawnLimit-*total ||
            fread(records+*total, sizeof(EnemySpawn), count, file) != count) return false;
        encounter->count = count;
    }
    header->count = encounter->count;
    for (unsigned i = 0; i < encounter->count; i++) {
        const EnemySpawn *spawn = &records[*total+i];
        if (spawn->slot >= EnemySpawnLimit ||
            (*used & (1u << spawn->slot)) || spawn->yaw >= 4096 || spawn->scripted > 1 ||
            spawn->difficulty < DifficultyEasy || spawn->difficulty > DifficultyHard ||
            spawn->x <= -4096*1024 || spawn->x >= 4096*1024 ||
            spawn->z <= -4096*1024 || spawn->z >= 4096*1024)
            return false;
        *used |= 1u << spawn->slot;
    }
    *total += encounter->count;
    return true;
}

static unsigned freeActor(void)
{
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlot *slot = enemySlot(actors[i]);
        if (!slot->active && !slot->spawn.scripted) return i;
    }
    return actorCount;
}

static void assignActor(unsigned index, EnemyEncounter *encounter, const EnemySpawn *spawn)
{
    if (index == actorCount) actorCount++;
    if (encounter->species->yields) yielding |= 1u<<index;
    else yielding &= ~(1u<<index);
    actors[index] = (EnemySlotRef){encounter, index};
    encounter->slots[index] = (EnemySlot){.spawn = *spawn};
    swings[index] = (CombatSwing){0};
    pending &= ~(1u << spawn->slot);
}

bool enemyLoad(FILE *const files[], unsigned count, MapOverlay map, unsigned group)
{
    if (!files || !count || count > EnemyTextureSlots || encounterCount || map >= MapOverlayCount) return false;
    liveLimit = mapEnemyLimit(map, gameDifficulty());
    if (!liveLimit || liveLimit > EnemySlotLimit) return false;
    EnemyEncounterHeader headers[EnemyTextureSlots];
    unsigned total = 0;
    uint32_t used = 0;
    for (unsigned i = 0; i < count; i++) {
        if (!readEncounter(files[i], map, group, &headers[i], &encounters[i], &total, &used)) return false;
        for (unsigned j = 0; j < i; j++)
            if (encounters[i].species == encounters[j].species) return false;
    }

    for (unsigned i = 0; i < count; i++) {
        EnemyEncounter *encounter = &encounters[i];
        if (!encounter->species->load(files[i], &headers[i], encounter, i)) {
            enemyUnload();
            return false;
        }
        encounterCount++;
        for (unsigned j = 0; j < encounter->count; j++) {
            EnemySpawn *spawn = &encounter->spawns[j];
            if (encounter->species->prepareSpawn && !encounter->species->prepareSpawn(map,spawn)) continue;
            bySlot[spawn->slot].species = i;
            bySlot[spawn->slot].offset = j;
            if (spawn->scripted) {
                if (actorCount == liveLimit) {
                    enemyUnload();
                    return false;
                }
                assignActor(actorCount, encounter, spawn);
            } else pending |= 1u << spawn->slot;
        }
    }
    enemyRandomState = 0x1624eu;
    return true;
}

static void spawnActor(EnemySlotRef ref)
{
    EnemySlot *slot = enemySlot(ref);
    ref.encounter->species->spawn(ref.index, &slot->spawn);
    slot->active = true;
}

bool enemyReleaseSlot(unsigned slot, CameraVector position, int yaw)
{
    if (position.y < INT16_MIN || position.y > INT16_MAX) return false;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlot *actor = enemySlot(actors[i]);
        EnemySpawn *spawn = &actor->spawn;
        if (spawn->slot != slot || !spawn->scripted) continue;
        if (spawn->difficulty > gameDifficulty() || !gameEnemyAlive(actors[i].encounter->map, slot))
            return false;
        spawn->x = position.x;
        spawn->y = position.y;
        spawn->z = position.z;
        spawn->yaw = yaw&4095;
        // A scripted actor is already present, even inside the 20 m exclusion.
        spawn->scripted = 0;
        spawnActor(actors[i]);
        return true;
    }
    return false;
}

// USA Game_NpcRoomInitSpawn and Math_Distance2dCheck (npc_main.c).
// GameBoot_NpcInit and GameBoot_InGameInit include the inner circle.
// The running field only admits new spawns in the outer two metres.
static bool inSpawnRange(const EnemySpawn *spawn, int x, int z, bool entering)
{
    int dx = spawn->x-x, dz = spawn->z-z;
    if (abs(dx) > 22*4096 || abs(dz) > 22*4096) return false;
    // Truncate each squared Q12 component separately before adding.
    int squared = ((int64_t)dx*dx >> 12) + ((int64_t)dz*dz >> 12);
    return squared <= 22*22*4096 && (entering || squared > 20*20*4096);
}

static void spawnNearby(int x, int z, bool entering)
{
    if (!pending) return;
    unsigned index = freeActor();
    for (uint32_t mask = pending; mask && index < liveLimit; mask &= mask-1) {
        unsigned slot = __builtin_ctz(mask);
        EnemyEncounter *encounter = &encounters[bySlot[slot].species];
        const EnemySpawn *spawn = &encounter->spawns[bySlot[slot].offset];
        if (!inSpawnRange(spawn, x, z, entering) || spawn->difficulty > gameDifficulty() ||
            !gameEnemyAlive(encounter->map, slot)) continue;
        assignActor(index, encounter, spawn);
        spawnActor(actors[index]);
        index = freeActor();
    }
}

// MAP2_S00 sharedFunc_800DD13C clears field_228C before Chara_Spawn.
// Reinforcements may share a spawn ID, but each needs a free actor.
// The additional five-bird cap is above Old Town's four live slots.
void enemySummon(const EnemyEncounter *encounter, unsigned slot, int x, int z, unsigned step)
{
    if (slot >= EnemySpawnLimit) return;
    EnemyEncounter *owner = &encounters[bySlot[slot].species];
    unsigned index = freeActor();
    if (owner != encounter || index >= liveLimit || bySlot[slot].offset >= owner->count) return;
    EnemySpawn spawn = owner->spawns[bySlot[slot].offset];
    if (spawn.slot != slot || spawn.scripted || spawn.flags != step || spawn.difficulty > gameDifficulty()) return;
    spawn.x = x;
    spawn.z = z;
    spawn.yaw = 0;
    assignActor(index,owner,&spawn);
    spawnActor(actors[index]);
}

unsigned enemyOtherBodies(unsigned self, CombatCylinder bodies[EnemySlotLimit])
{
    unsigned count = 0;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (i == self || !enemySlot(ref)->active) continue;
        CombatCylinder body = ref.encounter->species->bodyShape(ref.index);
        if (body.radius > 0) bodies[count++] = body;
    }
    return count;
}

void enemySpawnOnEntry(int x, int z)
{
    observerX = x;
    observerZ = z;
    spawnNearby(x, z, true);
}

void enemyRecordDefeat(const EnemyEncounter *current, unsigned index)
{
    gameEnemyDefeat(current->map, current->slots[index].spawn.slot);
}

bool enemyClaimGrab(const EnemyEncounter *encounter, unsigned index)
{
    if (grabOwner.encounter) return false;
    grabOwner.encounter = encounter;
    grabOwner.index = index;
    return true;
}

void enemyReleaseGrab(const EnemyEncounter *encounter, unsigned index)
{
    if (grabOwner.encounter == encounter && grabOwner.index == index) grabOwner.encounter = NULL;
}

static bool grabPending(EnemySlotRef ref)
{
    const EnemySpecies *species = ref.encounter->species;
    return enemySlot(ref)->active && species->grabPending && species->grabPending(ref.index);
}

// npc_main.c converts each coordinate to Q6 before squaring and truncates
// each axis separately. Values past the unload threshold need no precision.
static unsigned distanceSquared(int x, int z, CameraVector pos)
{
    int dx = (pos.x >> 6) - (x >> 6), dz = (pos.z >> 6) - (z >> 6);
    if (abs(dx) >= 41*64 || abs(dz) >= 41*64) return 41*41;
    return (dx*dx >> 12) + (dz*dz >> 12);
}

// Game_NpcUpdate and Camera_Distance2dGet. With a flashlight available,
// quantize each actor independently. The camera path quantizes the delta.
static bool visible(CameraVector pos, const CameraPose *camera)
{
    if (!camera) return distanceSquared(observerX,observerZ,pos) <= 15*15;
    int dx = (camera->x-pos.x)>>6, dz = (camera->z-pos.z)>>6;
    if (abs(dx) >= 16*64 || abs(dz) >= 16*64) return false;
    return (dx*dx>>12)+(dz*dz>>12) <= 15*15;
}

static int radioChunk(int position)
{
    return (position + 4*40*4096)/(40*4096);
}

unsigned enemyRadioSources(int x, int z, bool sameChunkOnly, EnemyRadioSource out[EnemyRadioLimit])
{
    unsigned count = 0;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        EnemyLocation actor = ref.encounter->species->location(ref.index);
        if (!actor.alive || actor.radioSilent) continue;
        CameraVector pos = actor.position;
        unsigned distance = distanceSquared(x, z, pos);
        if (distance >= 32*32 || (sameChunkOnly &&
            (radioChunk(x) != radioChunk(pos.x) || radioChunk(z) != radioChunk(pos.z)))) continue;
        unsigned j = 0;
        while (j < count && out[j].distanceSquared <= distance) j++;
        if (j == EnemyRadioLimit) continue;
        if (count < EnemyRadioLimit) count++;
        for (unsigned k = count-1; k > j; k--) out[k] = out[k-1];
        out[j] = (EnemyRadioSource){pos.x, pos.z, enemySlot(ref)->spawn.slot, distance};
    }
    return count;
}

// Horizontal Los_CharaHitCheck probes use Ray_GeomAndCharaTraceGetAlt.
// Reject distant actors before projecting onto the short segment.
static bool pathHits(CombatPoint from, CombatPoint to, CombatCylinder c)
{
    if (from.y < c.topY || from.y > c.bottomY || c.radius <= 0) return false;
    int dx = to.x-from.x, dz = to.z-from.z, x = c.x-from.x, z = c.z-from.z;
    if (abs(x) > abs(dx)+c.radius || abs(z) > abs(dz)+c.radius) return false;
    int dot = dx*x+dz*z, length = dx*dx+dz*dz;
    if (dot >= length) {
        x -= dx;
        z -= dz;
    } else if (dot > 0) {
        int cross = dx*z-dz*x;
        return (int64_t)cross*cross < (int64_t)length*c.radius*c.radius;
    }
    return x*x+z*z < c.radius*c.radius;
}

// charaGroupFlags[3] bit 1 inhibits a new Creeper attack while another
// slot is attacking. Derive it from live states so unload cannot leak it.
bool enemyAttackActive(void)
{
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        const EnemySpecies *species = ref.encounter->species;
        if (enemySlot(ref)->active && species->attacking && species->attacking(i)) return true;
    }
    return false;
}

bool enemyPathBlocked(unsigned self, CombatPoint player, CombatPoint from, CombatPoint to)
{
    CombatCylinder harry = {player.x,player.z,player.y-6553,player.y,942};
    if (pathHits(from,to,harry)) return true;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (ref.index == self || !enemySlot(ref)->active) continue;
        if (pathHits(from,to,ref.encounter->species->hitShape(ref.index))) return true;
    }
    return collisionBlocksLine(from,to);
}

// USA Collision_MoveOffsetDampen. Lower-priority cylinders slow an
// approaching mover by at most 40% each. Sideways and retreating steps keep
// their speed. Ignore the first 0.06 m of contact in the mover's Q8 query.
static void dampen(CombatCylinder body, int *dx, int *dz)
{
    if (!yielding || (!*dx && !*dz)) return;
    int alpha = 4096;
    for (unsigned mask = yielding; mask; mask &= mask-1) {
        EnemySlotRef ref = actors[__builtin_ctz(mask)];
        const EnemySpecies *species = ref.encounter->species;
        if (!enemySlot(ref)->active) continue;
        CombatCylinder other = species->bodyShape(ref.index);
        if (!other.radius || body.topY-81 > other.bottomY || body.bottomY-81 < other.topY) continue;
        int x = other.x-body.x, z = other.z-body.z;
        int range = body.radius+other.radius+409;
        if (abs(x) > range || abs(z) > range || (int)sqrt32(x*x+z*z) > range) continue;
        int angle = combatDirection(x,z)-combatDirection(*dx,*dz);
        int loss = (cosLerp(angle*8)*3)>>1;
        if (loss > 0) alpha -= loss < 1638 ? loss : 1638;
    }
    if (alpha == 4096) return;
    if (alpha < 1638) alpha = 1638;
    *dx = (*dx*alpha)>>12;
    *dz = (*dz*alpha)>>12;
}

static CombatCylinder playerBody(CombatPoint player)
{
    return (CombatCylinder){player.x,player.z,player.y-6553,player.y,1228};
}

void enemyMovePlayer(int *x, int *z, int dx, int dz, int floor)
{
    dampen(playerBody((CombatPoint){*x,floor,*z}),&dx,&dz);
    collisionMove(x,z,dx,dz,floor);
}

// func_8006A4A8 tests the moving character against the other character's
// current position. Apply corrections to the mover through wall constraints.
static void separate(CombatCylinder *body, CombatCylinder obstacle, bool priority, bool flying)
{
    if (!obstacle.radius || body->topY > obstacle.bottomY || body->bottomY < obstacle.topY) return;
    int radius = body->radius+obstacle.radius;
    if (priority) radius = ((body->radius>>4)+(obstacle.radius>>4)-15)*16;
    int x = body->x-obstacle.x, z = body->z-obstacle.z;
    if (abs(x) >= radius || abs(z) >= radius) return;
    int distance = sqrt32(x*x+z*z);
    if (distance >= radius) return;
    int depth = radius-distance;
    int pushX = distance ? x*depth/distance : radius;
    int pushZ = distance ? z*depth/distance : 0;
    (flying ? collisionMoveFlying : collisionMoveActor)(&body->x,&body->z,pushX,pushZ,body->bottomY,body->radius);
}

void enemyYieldToPlayer(CombatCylinder *body, CombatPoint player)
{
    separate(body,playerBody(player),false,false);
}

void enemyMoveBody(const EnemySpecies *species, unsigned index, CombatCylinder *body, int dx, int dz)
{
    if (body->radius && !species->yields) dampen(*body,&dx,&dz);
    (species->flying ? collisionMoveFlying : collisionMoveActor)(&body->x,&body->z,dx,dz,body->bottomY,body->radius);
    if (!body->radius) return;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        const EnemySpecies *other = ref.encounter->species;
        if (!enemySlot(ref)->active || (other == species && ref.index == index)) continue;
        separate(body,other->bodyShape(ref.index),other->yields && !species->yields,species->flying);
    }
}

static void resolvePlayerStep(int *x, int *z)
{
    if (!yielding) return;
    CombatCylinder body = playerBody((CombatPoint){*x,collisionFloor(*x,*z).height,*z});
    for (unsigned mask = yielding; mask; mask &= mask-1) {
        EnemySlotRef ref = actors[__builtin_ctz(mask)];
        const EnemySpecies *species = ref.encounter->species;
        if (!enemySlot(ref)->active) continue;
        separate(&body,species->bodyShape(ref.index),true,false);
    }
    *x = body.x;
    *z = body.z;
}

// Collision_CharaCollisionSetup tests the animated cylinder against
// Harry's outer 0.3 m cylinder, independent of the smaller weapon target.
void enemySeparatePlayer(const EnemyPlayer *player, CombatCylinder body)
{
    if (!body.radius || enemyGrabbed()) return;
    int *x = player->x, *z = player->z;
    int radius = body.radius+1228;
    int dx = *x-body.x, dz = *z-body.z;
    if (abs(dx) >= radius || abs(dz) >= radius) return;
    int distance = enemyDistance(dx,dz);
    if (!distance || distance >= radius) return;
    int y = collisionFloor(*x,*z).height;
    if (y >= body.topY && y-6553 <= body.bottomY)
        collisionMove(x,z,dx*(radius-distance)/distance,dz*(radius-distance)/distance,y);
}

static void updateActiveSlots(int x, int z)
{
    // Game_NpcRoomInitSpawn runs before Game_NpcUpdate releases distant actors.
    spawnNearby(x, z, false);
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        const EnemySpecies *species = ref.encounter->species;
        EnemyLocation actor = species->location(ref.index);
        int limit = actor.corpse && !lightingInterior() ? 24 : 40;
        if (distanceSquared(x, z, actor.position) <= limit*limit) continue;
        enemyReleaseGrab(ref.encounter, ref.index);
        if (species->deactivate) species->deactivate(ref.index);
        enemySlot(ref)->active = false;
        if ((int)i == gunTarget) enemyDropTarget();
        if ((int)i == attackTarget) attackTarget = -1;
        unsigned slot = enemySlot(ref)->spawn.slot;
        if (!ref.encounter->spawns[bySlot[slot].offset].scripted) pending |= 1u << slot;
    }
}

CombatContact enemyTick(int *x, int *z, int yaw, int dt, bool targetable, bool struggle)
{
    EnemyPlayer player = {x, z, yaw, dt, targetable, struggle};
    CombatContact result = {0};
    updateActiveSlots(*x, *z);
    bool grabInProgress = enemyGrabbed();
    if (!grabInProgress) resolvePlayerStep(x,z);
    for (unsigned i = 0; i < actorCount && !grabInProgress; i++)
        grabInProgress = grabPending(actors[i]);
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        CombatContact hit = ref.encounter->species->tick(ref.encounter, ref.index, &player, grabInProgress);
        grabInProgress = grabInProgress || enemyGrabbed() || grabPending(ref);
        if (!targetable) continue;
        result.damage += hit.damage;
        result.fatal |= hit.fatal;
        if (hit.stagger) {
            result.stagger = true;
            result.feet = hit.feet;
            result.pushYaw = hit.pushYaw;
        }
    }
    observerX = *x;
    observerZ = *z;
    return result;
}

void enemySoundTick(int playerX, int playerZ, const CameraPose *view, int dt)
{
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        const EnemySpecies *species = ref.encounter->species;
        if (enemySlot(ref)->active && species->soundTick) species->soundTick(ref.index, playerX, playerZ, view, dt);
    }
}

static void damageEnemy(EnemySlotRef target, CombatContact hit, EnemyImpact impact, CombatPoint source)
{
    KillType type = (impact == HitBullet || impact == HitHeavyShot) ? ShootingKill : FightingKill;
    const EnemySpecies *species = target.encounter->species;
    EnemyLocation location = species->location(target.index);
    if (!hit.damage || !location.alive) return;
    // Combat_HitApply quadruples close attacks before CharaFlag_Hit is latched.
    if (type == FightingKill && location.unaware) hit.damage *= 4;
    enemyReleaseGrab(target.encounter, target.index);
    enemySlot(target)->impact = impact;
    species->takeDamage(target.index, hit.damage, source, hit.impulse);
    if (!species->location(target.index).alive) gameRecordKill(type);
}

// func_8005CD38 mode 5 searches a circle in front of the hand, sorting
// visible targets by distance. Turn the actor, never redirect a contact.
int enemyMeleeFacing(CombatPoint hand, int x, int z, int yaw, int dt, bool dark)
{
    int radius = (dark ? 1 : 3)*4096;
    int cx = hand.x+((radius*sinLerp(yaw*8))>>12);
    int cz = hand.z+((radius*cosLerp(yaw*8))>>12);
    int closest = 2*radius+1, delta = 0;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        CombatCylinder target = ref.encounter->species->hitShape(ref.index);
        int dx = target.x-cx, dz = target.z-cz;
        if (!target.radius || abs(dx) > radius || abs(dz) > radius || dx*dx+dz*dz > radius*radius)
            continue;
        int distance = enemyDistance(target.x-hand.x, target.z-hand.z);
        if (distance >= closest || collisionBlocksLine(hand, combatCylinderCenter(&target))) continue;
        closest = distance;
        delta = enemyAngleDelta(combatDirection(target.x-x, target.z-z), yaw);
    }
    int step = dt*15 >> 4;
    if (abs(delta) >= 128 && abs(delta) > step) delta = delta < 0 ? -step : step;
    return (yaw+delta)&4095;
}

static bool finishPosition(EnemySlotRef ref, CombatPoint *position, int *radius)
{
    if (!enemySlot(ref)->active) return false;
    const EnemySpecies *species = ref.encounter->species;
    EnemyLocation actor = species->location(ref.index);
    if (!actor.alive || !actor.finishRadius) return false;
    CombatCylinder body = species->hitShape(ref.index);
    if (!body.radius) return false;
    *position = (CombatPoint){body.x, actor.position.y, body.z};
    if (radius) *radius = actor.finishRadius;
    return true;
}

// func_8007F95C chooses the first susceptible slot inside an asymmetric
// facing arc. Measure to the animated hit box, not the root of the model.
int enemyFinishTarget(CombatPoint feet, int yaw)
{
    for (unsigned i = 0; i < actorCount; i++) {
        CombatPoint position;
        int radius;
        if (!finishPosition(actors[i], &position, &radius)) continue;
        int dx = position.x-feet.x, dz = position.z-feet.z;
        if (abs(position.y-feet.y) >= 1228 || abs(dx) > radius || abs(dz) > radius ||
            dx*dx+dz*dz > radius*radius) continue;
        int angle = enemyAngleDelta(combatDirection(dx,dz), yaw);
        if ((unsigned)(angle+1023) < 2303 && !collisionBlocksLine(feet, position)) return i;
    }
    return -1;
}

bool enemyFinishPosition(unsigned target, CombatPoint *position)
{
    return target < actorCount && finishPosition(actors[target], position, NULL);
}

bool enemyMelee(const MeleeStrike *strike, CombatAim aim, CombatPoint *impact)
{
    // Each target owns its hit window. A hit on one actor must not consume
    // the swing for another, or repeat a blunt impact on the next tick.
    if (strike->start) memset(swings, 0, sizeof swings);
    bool contact = false;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        CombatCylinder target = ref.encounter->species->hitShape(ref.index);
        if (!target.radius) continue;
        CombatMelee attack = strike->attack;
        if (strike->finisher && ref.encounter->species->location(ref.index).finishRadius)
            attack.damage = 1000; // Combat_HitApply, CharaFlag_Unk2.
        CombatContact hit = combatMelee(&attack, &swings[i], strike->frame, aim, &target,
                                        collisionBlocksLine, &enemyRandomState);
        if (!hit.damage) continue;
        damageEnemy(ref,hit,attack.slash ? HitSlash : strike->pipeTap ? HitPipeTap : HitBlunt,aim.origin);
        *impact = combatCylinderCenter(&target);
        contact = true;
    }
    return contact;
}

void enemyDropTarget(void)
{
    gunTarget = attackTarget = -1;
}

int enemyGunTarget(void) { return gunTarget; }

int enemyGunBearing(int x, int z)
{
    if (gunTarget < 0) return -1;
    EnemySlotRef ref = actors[gunTarget];
    CombatCylinder body = ref.encounter->species->hitShape(ref.index);
    if (!body.radius) {
        enemyDropTarget();
        return -1;
    }
    return combatDirection(body.x-x,body.z-z);
}

// Player_CombatStateUpdate and Player_UpperBodyUpdate use different
// searches for ready, trigger, moving lock and the attack itself.
int enemyGunSearch(GunSearch search, CombatPoint origin, int yaw, int bearing, bool automatic)
{
    if (search == GunRaise) enemyDropTarget();
    AimScene scene = {.from=origin,.yaw=yaw,.current=gunTarget,.bearing=bearing,.count=actorCount};
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        const EnemySpecies *species = ref.encounter->species;
        EnemyLocation location = species->location(i);
        if (!location.alive) continue;
        scene.bodies[i] = species->hitShape(i);
        // func_8005CD38 and func_8005D50C target position.vy + box.offsetY.
        scene.height[i] = species->aimHeight ? species->aimHeight(i) : location.watchY;
        scene.down[i] = location.finishRadius > 0;
    }
    bool dark = lightingDark();
    int range = (dark ? 3 : 10)*4096;
    int radius = dark ? 8601 : 28672;
    if (search == GunRaise && automatic)
        gunTarget = aimSelect(&scene,AimWeighted,dark ? 3686 : 12288,radius);
    else if (search == GunTrigger)
        gunTarget = aimSelect(&scene,AimNearest,radius,radius);
    else if (search == GunLeft || search == GunRight)
        gunTarget = aimSelect(&scene,search == GunRight ? AimRight : AimLeft,dark ? 1365 : 2730,range);
    else {
        int selected = aimSelect(&scene,AimCone,search == GunTrack && dark ? 284 : 568,range);
        if (search == GunAttack) {
            attackTarget = automatic && selected >= 0 ? aimCloser(&scene,selected) : gunTarget;
            if (attackTarget >= 0) {
                CombatCylinder body = scene.bodies[attackTarget];
                CombatPoint tip = {body.x,scene.height[attackTarget],body.z};
                attackAim = combatAimAt(origin,tip);
            }
            return gunTarget;
        }
        gunTarget = search == GunTrack && selected != gunTarget ? -1 : selected;
    }
    attackTarget = gunTarget;
    return gunTarget;
}

static EnemySlotRef shotTarget(const CombatFirearm *firearm, CombatPoint actor, int yaw,
                               CombatCylinder *cylinder)
{
    if (attackTarget >= 0 && firearm->aimRange) {
        EnemySlotRef ref = actors[attackTarget];
        *cylinder = ref.encounter->species->hitShape(ref.index);
        if (cylinder->radius) return ref;
    }
    EnemySlotRef best = {0};
    int x = actor.x, z = actor.z;
    CombatPoint muzzle = {x, actor.y+firearm->muzzleY, z};
    int closest = firearm->range+4096;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        CombatCylinder target = ref.encounter->species->hitShape(ref.index);
        int dx = target.x-x, dz = target.z-z;
        if (!target.radius || abs(dx) > closest || abs(dz) > closest) continue;
        int distance = enemyDistance(dx, dz);
        if (distance < closest && distance <= firearm->range+target.radius &&
            abs(enemyAngleDelta(combatDirection(dx, dz), yaw)) <= firearm->aimAngle &&
            !collisionBlocksLine(muzzle, combatCylinderCenter(&target))) {
            best = ref;
            *cylinder = target;
            closest = distance;
        }
    }
    return best;
}

bool enemyShotTarget(const CombatFirearm *firearm, CombatPoint actor, int yaw, CombatCylinder *target)
{
    return shotTarget(firearm,actor,yaw,target).encounter != NULL;
}

bool enemyShot(const CombatFirearm *firearm, int x, int z, int yaw, CombatPoint *impact)
{
    if (!actorCount) return false;
    CombatPoint actor = {x, collisionFloor(x, z).height, z};
    CombatCylinder bodies[EnemySlotLimit] = {0};
    CombatContact hits[EnemySlotLimit];
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (enemySlot(ref)->active) bodies[i] = ref.encounter->species->hitShape(i);
    }
    CombatShot shot;
    if (firearm->aimRange && attackTarget >= 0 && gunTarget >= 0) {
        // Combat_AttackUpdate uses the original lock for the distance bonus,
        // even if func_8005D50C redirected the attack toward a closer body.
        EnemySlotRef ref = actors[gunTarget];
        EnemyLocation lock = ref.encounter->species->location(ref.index);
        int dx = (lock.position.x-x)>>6, dy = (lock.position.y-actor.y)>>6, dz = (lock.position.z-z)>>6;
        shot = (CombatShot){attackAim,dx*dx+dy*dy+dz*dz,lock.finishRadius > 0};
    } else {
        CombatCylinder target;
        bool found = firearm->aimRange && enemyShotTarget(firearm,actor,yaw,&target);
        shot = combatShot(firearm,actor,yaw,found ? &target : NULL,collisionBlocksLine);
    }
    if (!combatVolley(firearm,shot,bodies,actorCount,hits,collisionBlocksLine,&enemyRandomState,impact))
        return false;
    for (unsigned i = 0; i < actorCount; i++)
        if (hits[i].damage) damageEnemy(actors[i],hits[i],firearm->heavy ? HitHeavyShot : HitBullet,actor);
    return true;
}

bool enemyCameraFocus(int x, int z, CameraFocus *focus)
{
    bool found = false;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        EnemyLocation actor = ref.encounter->species->location(ref.index);
        CameraFocus candidate;
        if (!actor.alive || !cameraFocusEnemy((CameraVector){x, 0, z}, actor.position, actor.watchY, &candidate))
            continue;
        if (!found || candidate.distance < focus->distance) *focus = candidate;
        found = true;
    }
    return found;
}

void enemyDraw(unsigned fog, const Flashlight *lamp)
{
    if (!actorCount) return;
    RoomOrigin origin = roomOrigin();
    const CameraPose *camera = lightingAllowsFlashlight() ? NULL : playerView();
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        const EnemySpecies *species = ref.encounter->species;
        EnemyLocation actor = species->location(ref.index);
        if (!visible(actor.position,camera)) continue;
        unsigned color = lightingActorColor(lamp, (actor.position.x-origin.x)>>4, actor.watchY>>4,
                                            (actor.position.z-origin.z)>>4, actor.yaw);
        species->draw(ref.index, origin, fog, color);
    }
}

bool enemyGrabbed(void) { return grabOwner.encounter != NULL; }
bool enemyGrabFromBehind(void)
{
    return grabOwner.encounter && grabOwner.encounter->species->grabFromBehind &&
           grabOwner.encounter->species->grabFromBehind(grabOwner.index);
}

int enemyGrabFacing(int playerYaw)
{
    if (!grabOwner.encounter || !grabOwner.encounter->species->grabFacing) return playerYaw;
    return grabOwner.encounter->species->grabFacing(grabOwner.index, playerYaw);
}
