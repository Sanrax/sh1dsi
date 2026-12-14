#include <assert.h>
#include <stdio.h>
#include "player_health.h"

static void checkCondition(int at, unsigned red, unsigned green, unsigned step)
{
    playerHealthRestore(&(GameState){.playerHealth=at});
    HealthCondition actual = playerCondition();
    assert(actual.red == red && actual.green == green && actual.scanStep == step);
}

int main(void)
{
    const int unit = 4096;
    const int raw = 15*unit+3;
    for (int difficulty = -1; difficulty <= 1; difficulty++) {
        playerHealthRestore(NULL);
        playerTakeDamage(raw, false, MapSchoolUpper, difficulty);
        int adjusted = difficulty < 0 ? raw*3/4 : difficulty ? raw*6/4 : raw;
        assert(playerHealth() == MaxPlayerHealth-adjusted);
        playerTakeDamage(raw, false, Map0S00, difficulty);
        playerTakeDamage(raw, false, MapSchoolBoss, difficulty);
        assert(playerHealth() == MaxPlayerHealth-adjusted-3*raw);
        playerTakeDamage(INT32_MAX, false, MapOldTown, difficulty);
        assert(!playerHealth());
    }
    checkCondition(10*unit-1, 31, 0, 3);
    checkCondition(10*unit, 31, 0, 2);
    checkCondition(39*unit-1, 31, 0, 2);
    checkCondition(39*unit, 31, 20, 2);
    checkCondition(50*unit, 31, 20, 1);
    checkCondition(65*unit, 20, 31, 1);
    checkCondition(85*unit, 0, 31, 1);
    checkCondition(25*unit, 31, 0, 2);
    assert(!playerUseMedicine(ItemFirstAidKit) && playerHealth() == 25*unit);
    assert(inventoryAdd(ItemHealthDrink, 2) && inventoryAdd(ItemFirstAidKit, 1) && inventoryAdd(ItemAmpoule, 1));
    assert(playerUseMedicine(ItemHealthDrink) && playerHealth() == 65*unit);
    assert(playerUseMedicine(ItemFirstAidKit) && playerHealth() == MaxPlayerHealth);
    playerTakeDamage(85*unit, false, MapOldTown, DifficultyNormal);
    assert(playerUseMedicine(ItemAmpoule) && playerHealth() == MaxPlayerHealth);
    playerTakeDamage(15*unit, false, MapOldTown, DifficultyNormal);
    playerHealthTick(unit);
    GameState state = {0};
    playerHealthSave(&state);
    assert(state.playerHealth == 86*unit && state.healthSaturation == 299*unit);
    playerTakeDamage(0, true, MapSchoolBoss, DifficultyEasy);
    playerHealthTick(137);
    assert(!playerUseMedicine(ItemHealthDrink) && inventoryAmount(ItemHealthDrink) == 1);
    playerHealthSave(&state);
    assert(!state.playerHealth && !state.healthSaturation);
    state.playerHealth = 99*unit;
    state.healthSaturation = 137;
    playerHealthRestore(&state);
    playerHealthTick(137);
    assert(playerHealth() == 99*unit);
    puts("Verified incoming damage, opening and boss exceptions, health bands, medicine, saturation and death.");
}
