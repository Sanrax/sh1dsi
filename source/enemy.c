// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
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
    if (!species) return false;
    *encounter = (EnemyEncounter){.species = species, .map = map, .count = header->count};
    for (unsigned i = 0; i < encounter->count; i++) {
        EnemySpawn *spawn = &encounter->slots[i].spawn;
        if (fread(spawn, sizeof *spawn, 1, file) != 1 || spawn->slot >= 32 ||
            (*used & (1u << spawn->slot)) || spawn->yaw >= 4096 ||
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
    if (!files || !count || count > EnemyTextureSlots || encounterCount) return false;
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

static bool enemyActivateSlot(EnemySlotRef ref, int x, int z)
{
    EnemySlot *slot = enemySlot(ref);
    const EnemySpawn *spawn = &slot->spawn;
    const int distance = 22*4096;
    if (spawn->difficulty > gameDifficulty() || !gameEnemyAlive(ref.encounter->map, spawn->slot) ||
        abs(spawn->x-x) > distance || abs(spawn->z-z) > distance ||
        enemyDistance(spawn->x-x, spawn->z-z) > distance)
        return false;
    ref.encounter->species->spawn(ref.index, spawn);
    slot->active = true;
    return true;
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

CombatContact enemyTick(int *x, int *z, int yaw, int health, int dt, bool struggle)
{
    EnemyPlayer player = {x, z, yaw, health, dt, struggle};
    CombatContact result = {0};
    bool grabInProgress = enemyGrabbed();
    for (unsigned i = 0; i < actorCount && !grabInProgress; i++)
        grabInProgress = grabPending(actors[i]);
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (!enemySlot(ref)->active && !enemyActivateSlot(ref, *x, *z)) continue;
        CombatContact hit = ref.encounter->species->tick(ref.encounter, ref.index, &player, grabInProgress);
        grabInProgress = grabInProgress || enemyGrabbed() || grabPending(ref);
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

void enemyShot(const CombatFirearm *firearm, int x, int z, int yaw)
{
    if (!actorCount) return;
    EnemySlotRef best = {0};
    CombatCylinder cylinder = {0};
    CombatPoint actor = {x, collisionFloor(x, z).height, z};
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
            cylinder = target;
            closest = distance;
        }
    }
    if (!best.encounter) return;
    int damage = combatFire(firearm, actor, yaw, &cylinder, collisionBlocksLine, &enemyRandomState);
    if (damage) {
        enemyReleaseGrab(best.encounter, best.index);
        best.encounter->species->takeDamage(best.index, damage*4096);
    }
}

bool enemyCameraFocus(int x, int z, CameraFocus *focus)
{
    bool found = false;
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        CameraVector position;
        int height;
        CameraFocus candidate;
        if (!enemySlot(ref)->active || !ref.encounter->species->watchPoint(ref.index, &position, &height) ||
            !cameraFocusEnemy((CameraVector){x, 0, z}, position, height, &candidate))
            continue;
        if (!found || candidate.distance < focus->distance) *focus = candidate;
        found = true;
    }
    return found;
}

void enemyDraw(unsigned fog, unsigned color)
{
    if (!actorCount) return;
    RoomOrigin origin = roomOrigin();
    for (unsigned i = 0; i < actorCount; i++) {
        EnemySlotRef ref = actors[i];
        if (enemySlot(ref)->active) ref.encounter->species->draw(ref.index, origin, fog, color);
    }
}

bool enemyGrabbed(void) { return grabOwner.encounter != NULL; }
bool enemyGrabFromBehind(void)
{
    return grabOwner.encounter && grabOwner.encounter->species->grabFromBehind(grabOwner.index);
}

int enemyGrabFacing(int playerYaw)
{
    return grabOwner.encounter ? grabOwner.encounter->species->grabFacing(grabOwner.index, playerYaw) : playerYaw;
}
