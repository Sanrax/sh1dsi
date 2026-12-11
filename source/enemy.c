// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "enemy_internal.h"
#include "game_state.h"

_Static_assert(sizeof(EnemySpawn) == 16, "enemy spawn record");
_Static_assert(sizeof(EnemyEncounterHeader) == 24, "enemy encounter header");

static const EnemySpecies *const speciesTable[] = {&stalkerSpecies};
static const EnemySpecies *species;
static EnemyEncounter encounter;

void enemyUnload(void)
{
    if (species) species->unload();
    species = NULL;
    encounter.count = 0;
}

bool enemyLoad(FILE *file, MapOverlay map)
{
    EnemyEncounterHeader header;
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHEF", 4) ||
        header.map != map || !header.count || header.count > EnemySlotLimit || header.reserved)
        return false;
    const EnemySpecies *requested = NULL;
    for (unsigned i = 0; i < sizeof speciesTable/sizeof speciesTable[0]; i++) {
        if (speciesTable[i]->type == header.type) {
            requested = speciesTable[i];
            break;
        }
    }
    if (!requested) return false;
    EnemyEncounter loaded = {.map = map, .count = header.count};
    uint32_t used = 0;
    for (unsigned i = 0; i < loaded.count; i++) {
        EnemySpawn *spawn = &loaded.slots[i].spawn;
        if (fread(spawn, sizeof *spawn, 1, file) != 1 || spawn->slot >= 32 ||
            (used & (1u << spawn->slot)) || spawn->yaw >= 4096 ||
            spawn->difficulty < DifficultyEasy || spawn->difficulty > DifficultyHard ||
            spawn->x <= -4096*1024 || spawn->x >= 4096*1024 ||
            spawn->z <= -4096*1024 || spawn->z >= 4096*1024)
            return false;
        used |= 1u << spawn->slot;
    }
    if (!requested->load(file, &header, &loaded, 0)) return false;
    if (species && species != requested) species->unload();
    encounter = loaded;
    species = requested;
    return true;
}

bool enemyActivateSlot(EnemyEncounter *current, unsigned index, int x, int z)
{
    EnemySlot *slot = &current->slots[index];
    const EnemySpawn *spawn = &slot->spawn;
    const int distance = 22*4096;
    if (spawn->difficulty > gameDifficulty() || !gameEnemyAlive(current->map, spawn->slot) ||
        abs(spawn->x-x) > distance || abs(spawn->z-z) > distance ||
        enemyDistance(spawn->x-x, spawn->z-z) > distance)
        return false;
    slot->active = true;
    return true;
}

void enemyRecordDefeat(const EnemyEncounter *current, unsigned index)
{
    gameEnemyDefeat(current->map, current->slots[index].spawn.slot);
}

CombatContact enemyTick(int *x, int *z, int yaw, int health, int dt, bool struggle)
{
    return species ? species->tick(&encounter, x, z, yaw, health, dt, struggle) : (CombatContact){0};
}

void enemySoundTick(int playerX, int playerZ, const CameraPose *view, int dt)
{
    if (species) species->soundTick(&encounter, playerX, playerZ, view, dt);
}

void enemyShot(const CombatFirearm *firearm, int x, int z, int yaw)
{
    if (species) species->shot(&encounter, firearm, x, z, yaw);
}

bool enemyCameraFocus(int x, int z, CameraFocus *focus)
{
    return species && species->cameraFocus(&encounter, x, z, focus);
}

void enemyDraw(unsigned fog, unsigned color)
{
    if (species) species->draw(&encounter, fog, color);
}

bool enemyGrabbed(void) { return species && species->grabbed(); }
bool enemyGrabFromBehind(void) { return species && species->grabFromBehind(); }
int enemyGrabFacing(int playerYaw) { return species ? species->grabFacing(playerYaw) : playerYaw; }
