// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include <string.h>
#include "collision.h"
#include "enemy_internal.h"
#include "game_state.h"
#include "vram_layout.h"

_Static_assert(sizeof(EnemySpawn) == 16, "enemy spawn record");
_Static_assert(sizeof(EnemyEncounterHeader) == 24, "enemy encounter header");

typedef struct {
    EnemyEncounter *encounter;
    unsigned index;
} EnemySlotRef;

static EnemyEncounter encounters[EnemyTextureSlots];
static EnemySlotRef actors[EnemySlotLimit];
static struct {
    const EnemyEncounter *encounter;
    unsigned index;
} grabOwner;
static unsigned encounterCount, actorCount;
uint32_t enemyRandomState;

static EnemySlot *enemySlot(EnemySlotRef ref)
{
    return &ref.encounter->slots[ref.index];
}

void enemyUnload(void)
{
    grabOwner.encounter = NULL;
    actorCount = 0;
    while (encounterCount) encounters[--encounterCount].species->unload();
}

static bool readEncounter(FILE *file, MapOverlay map, EnemyEncounterHeader *header,
                          EnemyEncounter *encounter, unsigned *total, uint32_t *used)
{
    if (!file || fread(header, sizeof *header, 1, file) != 1 || memcmp(header->magic, "SHEF", 4) ||
        header->map != map || !header->count || header->count > EnemySlotLimit-*total ||
        header->reserved)
        return false;
    const EnemySpecies *species = enemySpeciesForType(header->type);
    if (!species || !species->load || !species->unload || !species->spawn || !species->tick ||
        !species->bodyShape || !species->hitShape || !species->takeDamage || !species->location || !species->draw)
        return false;
    *encounter = (EnemyEncounter){.species = species, .map = map, .count = header->count};
    for (unsigned i = 0; i < encounter->count; i++) {
        EnemySpawn *spawn = &encounter->slots[i].spawn;
        if (fread(spawn, sizeof *spawn, 1, file) != 1 || spawn->slot >= 32 ||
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

bool enemyLoad(FILE *const files[], unsigned count, MapOverlay map)
{
    if (!files || !count || count > EnemyTextureSlots || encounterCount || map >= MapOverlayCount) return false;
    EnemyEncounterHeader headers[EnemyTextureSlots];
    unsigned total = 0;
    uint32_t used = 0;
    for (unsigned i = 0; i < count; i++) {
        if (!readEncounter(files[i], map, &headers[i], &encounters[i], &total, &used)) return false;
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
        // Keep PS1 spawn order across species files for ties and state updates.
        for (unsigned j = 0; j < encounter->count; j++) {
            unsigned pos = actorCount++;
            uint8_t slot = encounter->slots[j].spawn.slot;
            while (pos && enemySlot(actors[pos-1])->spawn.slot > slot) {
                actors[pos] = actors[pos-1];
                pos--;
            }
            actors[pos] = (EnemySlotRef){encounter, j};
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
static void activateSlot(EnemySlotRef ref, int x, int z, bool entering)
{
    const EnemySpawn *spawn = &enemySlot(ref)->spawn;
    if (spawn->scripted || spawn->difficulty > gameDifficulty() ||
        !gameEnemyAlive(ref.encounter->map, spawn->slot)) return;
    int dx = spawn->x-x, dz = spawn->z-z;
    if (abs(dx) > 22*4096 || abs(dz) > 22*4096) return;
    // Truncate each squared Q12 component separately before adding.
    int squared = ((int64_t)dx*dx >> 12) + ((int64_t)dz*dz >> 12);
    if (squared <= 22*22*4096 && (entering || squared > 20*20*4096)) spawnActor(ref);
}

void enemySpawnOnEntry(int x, int z)
{
    for (unsigned i = 0; i < actorCount; i++)
        if (!enemySlot(actors[i])->active) activateSlot(actors[i], x, z, true);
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

// Use the animated body cylinder for separation. Damage uses a distinct shape.
// Apply corrections through the same wall and prop constraints as regular motion.
void enemyMoveBody(const EnemySpecies *species, unsigned index, CombatCylinder *body, int dx, int dz)
{
    void (*move)(int *, int *, int, int, int, int) = species->flying ? collisionMoveFlying : collisionMoveActor;
    move(&body->x, &body->z, dx, dz, body->bottomY, body->radius);
    if (!body->radius) return;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        const EnemySpecies *other = ref.encounter->species;
        if (!enemySlot(ref)->active || (other == species && ref.index == index)) continue;
        CombatCylinder obstacle = other->bodyShape(ref.index);
        if (!obstacle.radius || body->topY > obstacle.bottomY || body->bottomY < obstacle.topY) continue;
        int radius = body->radius + obstacle.radius;
        int x = body->x-obstacle.x, z = body->z-obstacle.z;
        if (abs(x) >= radius || abs(z) >= radius) continue;
        unsigned distance = sqrt32((unsigned)x*x + (unsigned)z*z);
        if (distance >= (unsigned)radius) continue;
        int depth = radius-(int)distance;
        int pushX = distance ? x*depth/(int)distance : radius;
        int pushZ = distance ? z*depth/(int)distance : 0;
        move(&body->x, &body->z, pushX, pushZ, body->bottomY, body->radius);
    }
}

static void updateActiveSlots(int x, int z)
{
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) {
            activateSlot(ref, x, z, false);
            continue;
        }
        const EnemySpecies *species = ref.encounter->species;
        EnemyLocation actor = species->location(ref.index);
        if (distanceSquared(x, z, actor.position) <= 40*40) continue;
        enemyReleaseGrab(ref.encounter, ref.index);
        if (species->deactivate) species->deactivate(ref.index);
        enemySlot(ref)->active = false;
    }
}

CombatContact enemyTick(int *x, int *z, int yaw, int dt, bool targetable, bool struggle)
{
    EnemyPlayer player = {x, z, yaw, dt, targetable, struggle};
    CombatContact result = {0};
    updateActiveSlots(*x, *z);
    bool grabInProgress = enemyGrabbed();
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
            result.pushYaw = hit.pushYaw;
        }
    }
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

static void damageEnemy(EnemySlotRef target, int amount, KillType type, CombatPoint source)
{
    const EnemySpecies *species = target.encounter->species;
    if (!amount || !species->location(target.index).alive) return;
    enemyReleaseGrab(target.encounter, target.index);
    species->takeDamage(target.index, amount, source);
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
    static CombatSwing swings[EnemySlotLimit];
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
        damageEnemy(ref, hit.damage, FightingKill, aim.origin);
        *impact = combatCylinderCenter(&target);
        contact = true;
    }
    return contact;
}

static EnemySlotRef shotTarget(const CombatFirearm *firearm, CombatPoint actor, int yaw,
                               CombatCylinder *cylinder)
{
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
    CombatCylinder cylinder;
    EnemySlotRef best = shotTarget(firearm,actor,yaw,&cylinder);
    if (!best.encounter) return false;
    int damage = combatFire(firearm, actor, yaw, &cylinder, collisionBlocksLine, &enemyRandomState, impact);
    damageEnemy(best, damage*4096, ShootingKill, actor);
    return damage != 0;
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
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active) continue;
        const EnemySpecies *species = ref.encounter->species;
        EnemyLocation actor = species->location(ref.index);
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
