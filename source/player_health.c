// SPDX-License-Identifier: GPL-3.0-only
// Player_ReceiveDamage, Player_Control and item_screens_3, USA 1.1.
// Copyright (C) 2026 shdecompilations
#include "player_health.h"

int playerHealth(void) { return activeGame.playerHealth; }

void playerHealthRestore(const GameState *point)
{
    activeGame.playerHealth = point ? point->playerHealth : MaxPlayerHealth;
    activeGame.healthSaturation = point ? point->healthSaturation : 0;
}

void playerHealthSave(GameState *point)
{
    point->playerHealth = activeGame.playerHealth;
    point->healthSaturation = activeGame.healthSaturation;
}

HealthCondition playerCondition(void)
{
    unsigned hp = activeGame.playerHealth >> 12;
    return (HealthCondition){
        .red = hp < 65 ? 31 : hp < 85 ? 20 : 0,
        .green = hp < 39 ? 0 : hp < 65 ? 20 : 31,
        .scanStep = hp < 10 ? 3 : hp < 50 ? 2 : 1
    };
}

void playerTakeDamage(int amount, bool fatal, MapOverlay map, int difficulty)
{
    if (fatal) {
        activeGame.playerHealth = 0;
    } else if (amount > 0) {
        // MAP1_S05 subtracts body pressure directly. Ordinary attacks go
        // through Player_ReceiveDamage, with a separate opening scene rule.
        int quarters = 4;
        if (map == Map0S00) quarters = 8;
        else if (map != MapSchoolBoss) {
            if (difficulty == DifficultyEasy) quarters = 3;
            if (difficulty == DifficultyHard) quarters = 6;
        }
        int64_t damage = (int64_t)amount * quarters >> 2;
        activeGame.playerHealth = damage < activeGame.playerHealth ? activeGame.playerHealth-(int)damage : 0;
    }
    if (!activeGame.playerHealth) activeGame.healthSaturation = 0;
}

static void heal(int amount)
{
    activeGame.playerHealth += amount;
    if (activeGame.playerHealth > MaxPlayerHealth) activeGame.playerHealth = MaxPlayerHealth;
}

void playerHealthTick(int dt)
{
    if (activeGame.healthSaturation <= 0) return;
    activeGame.healthSaturation = activeGame.healthSaturation > dt ? activeGame.healthSaturation-dt : 0;
    if (activeGame.healthSaturation) heal(dt);
}

bool playerUseMedicine(ItemId item)
{
    int healing;
    switch (item) {
    case ItemHealthDrink: healing = 40*4096; break;
    case ItemFirstAidKit: healing = 80*4096; break;
    case ItemAmpoule: healing = MaxPlayerHealth; break;
    default: return false;
    }
    if (activeGame.playerHealth <= 0 || !inventoryRemove(item, 1)) return false;
    heal(healing);
    if (item == ItemAmpoule) activeGame.healthSaturation = AmpouleDuration;
    return true;
}
