// SPDX-License-Identifier: GPL-3.0-only
// Player_ReceiveDamage, Player_Control and item_screens_3, USA 1.1.
// Copyright (C) 2026 shdecompilations
#include "player_health.h"

static int harryHealth = MaxPlayerHealth, healthSaturation;

int playerHealth(void) { return harryHealth; }

void playerHealthRestore(const GameState *point)
{
    harryHealth = point ? point->playerHealth : MaxPlayerHealth;
    healthSaturation = point ? point->healthSaturation : 0;
}

void playerHealthSave(GameState *point)
{
    point->playerHealth = harryHealth;
    point->healthSaturation = healthSaturation;
}

HealthCondition playerCondition(void)
{
    unsigned hp = harryHealth >> 12;
    return (HealthCondition){
        .red = hp < 65 ? 31 : hp < 85 ? 20 : 0,
        .green = hp < 39 ? 0 : hp < 65 ? 20 : 31,
        .scanStep = hp < 10 ? 3 : hp < 50 ? 2 : 1
    };
}

void playerTakeDamage(int amount, bool fatal, MapOverlay map, int difficulty)
{
    if (fatal) {
        harryHealth = 0;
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
        harryHealth = damage < harryHealth ? harryHealth-(int)damage : 0;
    }
    if (!harryHealth) healthSaturation = 0;
}

static void heal(int amount)
{
    harryHealth += amount;
    if (harryHealth > MaxPlayerHealth) harryHealth = MaxPlayerHealth;
}

void playerHealthTick(int dt)
{
    if (healthSaturation <= 0) return;
    healthSaturation = healthSaturation > dt ? healthSaturation-dt : 0;
    if (healthSaturation) heal(dt);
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
    if (harryHealth <= 0 || !inventoryRemove(item, 1)) return false;
    heal(healing);
    if (item == ItemAmpoule) healthSaturation = AmpouleDuration;
    return true;
}
