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

// MAP2_S00 func_800EE518. After Split Head, selecting the school
// side temporarily uses the southern table without changing flag 173.
enum { TownGroupFlag = 172 };

unsigned gameTownGroup(const GameState *state)
{
    if (gameEvent(state, TownGroupFlag + TownEast)) return TownEast;
    if (gameEvent(state, TownGroupFlag + TownWest))
        return gameEvent(state, SplitHeadDefeated) && !gameEvent(state, ChurchMovieDone) ? TownSouth : TownWest;
    return gameEvent(state, TownGroupFlag + TownSouth) ? TownSouth : TownEast;
}

// func_800EB824 and func_800EE5D0. The first three enemy masks double
// as storage for these groups. Only slot 10 is live on this overlay.
bool gameTownSelect(GameState *state, unsigned group)
{
    if (group >= TownGroupCount || gameEvent(state, TownGroupFlag + group)) return false;
    for (unsigned i = 0; i < TownGroupCount; i++)
        gameSetEvent(state, TownGroupFlag + i, i == group);
    state->enemyAlive[MapOldTown] = state->enemyAlive[gameTownGroup(state)];
    return true;
}

void gameTownEnter(GameState *state)
{
    unsigned group = gameTownGroup(state);
    if (group == TownEast) gameSetEvent(state, TownGroupFlag, true);
    uint32_t alive = state->enemyAlive[group];
    // USA Map_WorldObjectsInit suppresses these slots on overlay load
    // only. Map_WorldObjectsUpdate writes the result back via func_800EE660.
    if (gameEvent(state, ArenaVictorySeen) && !gameEvent(state, GordonDoorOpen))
        alive &= ~((1u << 8) | (1u << 26) | (1u << 27));
    state->enemyAlive[MapOldTown] = state->enemyAlive[group] = alive;
}

void gameEnemyDefeat(unsigned map, unsigned slot)
{
    if (map >= EnemyMapCount || slot >= 32) return;
    activeGame.enemyAlive[map] &= ~(1u<<slot);
    if (map == MapOldTown)
        activeGame.enemyAlive[gameTownGroup(&activeGame)] = activeGame.enemyAlive[map];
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
