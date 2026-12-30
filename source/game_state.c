#include "game_state.h"
#include "map_discovery.h"
#include "radio.h"
#include "drawbridge.h"
#include "inspection.h"
#include "player.h"
#include "weapon.h"

GameState activeGame;

// func_80037E78 counts the lethal hit, independently of later despawn
// and Hard difficulty's chance of restoring the map spawn bit.
void gameRecordKill(KillType type)
{
    uint16_t *total = type == ShootingKill ? &activeGame.kills.shooting : &activeGame.kills.fighting;
    if (*total < KillLimit) (*total)++;
}

int gameDifficulty(void) { return activeGame.difficulty; }

bool gameEnemyAlive(unsigned map, unsigned slot)
{
    return map < EnemyMapCount && slot < 32 && (activeGame.enemyAlive[map] & (1u<<slot));
}

void gameEnemyDefeat(unsigned map, unsigned slot)
{
    if (map < EnemyMapCount && slot < 32) activeGame.enemyAlive[map] &= ~(1u<<slot);
}

// Sample the movement controller before deriving the notebook and map marks.
void gameStateCapture(void)
{
    playerSavePose(&activeGame);
    mapStoryMarks(&activeGame);
}

void gameStateRestore(void)
{
    // Earlier version 10 notebooks stored only the campaign bit. The
    // first notebook after victory is beyond the boiler return scene.
    if ((activeGame.campaignFlags & SplitHeadCleared) && !gameEvent(&activeGame, ArenaVictorySeen)) {
        gameSetEvent(&activeGame, ArenaIntroSeen, true);
        gameSetEvent(&activeGame, SplitHeadDefeated, true);
        gameSetEvent(&activeGame, ArenaVictorySeen, true);
        gameSetEvent(&activeGame, AlessaFilmSeen, true);
        gameSetEvent(&activeGame, BoilerReturnSeen, true);
        gameSetEvent(&activeGame, SchoolBellStarted, true);
    }
    gameSetSchoolFlags(&activeGame, activeGame.schoolFlags);
    drawbridgeRestore();
    lockerRestore();
    slotCancel();
    inventoryRestore(&activeGame.inventory);
    radioSilence();
    weaponRestore();
}
