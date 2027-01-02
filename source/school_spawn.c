// SPDX-License-Identifier: GPL-3.0-only
// USA MAP1_S00 through MAP1_S03, Map_WorldObjectsInit and npcSpawnEvent.
// Copyright (C) 2026 shdecompilations
#include "enemy_internal.h"
#include "game_state.h"

// Game_NpcRoomInitSpawn(false) runs the overlay callback before testing
// range and the saved mask. The port reloads the original records on entry.
bool schoolGreySpawn(MapOverlay map, EnemySpawn *spawn)
{
    const GameState *state = &activeGame;
    int slot = spawn->slot;
    bool easy = state->difficulty == DifficultyEasy;
    bool hard = state->difficulty == DifficultyHard;
    switch (map) {
    case MapSchoolGround: // func_800DA3FC
        if (easy && (slot == 3 || slot == 9)) return false;
        if (hard && slot >= 10 && slot <= 13) spawn->flags = slot == 10 ? 11 : 3;
        if (slot < 2 && gameEvent(state,SilverHeld)) spawn->flags = 3;
        break;
    case MapSchoolUpper: // func_800D9DDC
        if (easy && slot == 10) return false;
        if (hard && slot <= 2) spawn->flags = 3;
        if (!hard && slot == 0 && gameEvent(state,ChemicalTaken)) spawn->flags = 3;
        if (!hard && gameEvent(state,GoldHeld)) {
            if (slot == 1) spawn->flags = 3;
            if (!easy && slot == 2) spawn->flags = 7;
        }
        // Event 77 is the completed cat locker scene.
        if (state->lockerFlags & CatLockerOpened) {
            if (slot == 3) spawn->flags = 3;
            if (easy && slot == 7) return false;
        }
        break;
    case MapOtherworldGround: // func_800DEC88
        if (easy && (slot == 1 || slot == 3 || slot == 8)) return false;
        if (hard && (slot == 11 || slot == 13)) spawn->flags = 11;
        if (hard && slot >= 14) spawn->flags = 3;
        if (slot == 12 && gameEvent(state,ReceptionArrows)) {
            if (!hard) return false;
            // Chara_SpawnPositionSet arguments at 0x800DECC4, Q12(134.1, 21.3).
            spawn->x = 0x86199;
            spawn->z = 0x154cc;
        }
        break;
    case MapOtherworldUpper: // func_800DE624
        if (easy && (slot == 1 || (slot >= 5 && slot <= 7))) return false;
        if (!easy && (slot == 9 || slot == 10) && gameEvent(state,ClassroomKeyTaken)) spawn->flags = 3;
        if (gameEvent(state,LibraryReserveKeyTaken)) {
            if (hard && slot == 11) spawn->flags = 7;
            if ((!easy && slot == 12) || (hard && slot == 13) || slot == 15) spawn->flags = 3;
            if (slot == 14) spawn->flags = 11;
        }
        break;
    default:
        break;
    }
    return spawn->flags != 0;
}

// The second group uses save bits 16..31. The original callbacks number
// its slots from zero and apply the health test on room entry.
bool schoolCreeperSpawn(MapOverlay map, EnemySpawn *spawn)
{
    const GameState *state = &activeGame;
    int slot = spawn->slot-16;
    bool easy = state->difficulty == DifficultyEasy;
    bool hard = state->difficulty == DifficultyHard;
    if (map == MapOtherworldGround) { // func_800DEC88
        if (easy && slot == 1) return false;
        if (hard && slot <= 6 && !(slot&1)) spawn->flags = 13;
        if (hard && slot == 9) spawn->flags = 3;
        if (gameEvent(state,PhoneCallCompleted) && slot >= 7 && (slot != 9 || hard)) spawn->flags = 12;
    } else if (map == MapOtherworldUpper) { // func_800DE624
        if (easy && (slot == 5 || slot == 6)) return false;
        if (slot < 5) {
            int health = state->playerHealth - (easy ? 50 : hard ? 0 : 25)*4096;
            int threshold = slot == 0 ? 20 : slot <= 2 ? 60 : 80;
            spawn->flags = health > threshold*4096 ? 3 : 0;
        }
    }
    return spawn->flags != 0;
}
