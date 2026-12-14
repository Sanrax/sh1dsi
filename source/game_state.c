#include "game_state.h"
#include "map_discovery.h"
#include "radio.h"
#include "lighting.h"
#include "field_event.h"
#include "arena.h"
#include "boiler_gate.h"
#include "church_bell.h"
#include "drawbridge.h"
#include "inspection.h"
#include "phone.h"
#include "pickup.h"
#include "player.h"
#include "firearm.h"
#include "shotgun_stall.h"
#include "statue.h"
#include <string.h>

static uint32_t enemyAlive[EnemyMapCount];
static int difficulty;
static KillCounts kills;

// func_80037E78 counts the lethal hit, independently of later despawn
// and Hard difficulty's chance of restoring the map spawn bit.
void gameRecordKill(KillType type)
{
    uint16_t *total = type == ShootingKill ? &kills.shooting : &kills.fighting;
    if (*total < KillLimit) (*total)++;
}

int gameDifficulty(void) { return difficulty; }

bool gameEnemyAlive(unsigned map, unsigned slot)
{
    return map < EnemyMapCount && slot < 32 && (enemyAlive[map] & (1u<<slot));
}

void gameEnemyDefeat(unsigned map, unsigned slot)
{
    if (map < EnemyMapCount && slot < 32) enemyAlive[map] &= ~(1u<<slot);
}

void gameStateCapture(GameState *state, bool pianoSolved, unsigned townFlags)
{
    playerSavePose(state);
    firearmSave(state);
    state->itemToggles = (radioEnabled() ? RadioOn : 0) | (lightingEnabled() ? 0 : FlashlightOff);
    state->inventory = *inventoryCurrent();
    memcpy(state->enemyAlive, enemyAlive, sizeof enemyAlive);
    state->difficulty = difficulty;
    state->kills = kills;
    state->flags = (state->flags & NotebookRead) | (pianoSolved ? PianoSolved : 0) |
                   pickupFlags() | statueFlags() | towerFlags() |
                   (latchUnlocked() ? LatchOpen : 0) | (boilerPowered() ? BoilerPowered : 0);
    state->schoolFlags = townFlags | fieldEventChurchFlags() | roofDrainFlags() | schoolDoorFlags() |
                         pickupSupplyFlags() | pickupChurchFlags() | drawbridgeFlags() |
                         (boilerGateOpened() ? BasementGateOpen : 0) |
                         (shotgunStallOpened() ? ShotgunStallOpen : 0);
    state->lockerFlags = lockerFlags();
    state->campaignFlags = (arenaCleared() ? SplitHeadCleared : 0) |
                           (pickupGordonKeyTaken() ? GordonKeyTaken : 0) |
                           (churchBellMarked() ? ChurchMarked : 0);
    gameSetEvent(state, PictureCardDoorOpened, slotUnlocked());
    gameSetEvent(state, CardSlotInspected, slotInspected());
    gameSetEvent(state, WestHallUnlatched, westLatchUnlocked());
    gameSetEvent(state, PhoneCallCompleted, phoneComplete());
    mapStoryMarks(state);
}

void gameStateRestore(const GameState *state)
{
    memcpy(enemyAlive, state->enemyAlive, sizeof enemyAlive);
    difficulty = state->difficulty;
    kills = state->kills;
    pickupRestore(state->flags);
    statueRestore(state->flags);
    towerRestore(state->flags);
    roofDrainRestore(state->schoolFlags);
    schoolDoorRestore(state->schoolFlags);
    pickupRestoreChurch(state->schoolFlags);
    fieldEventRestoreChurch(state->schoolFlags);
    drawbridgeRestore(state->schoolFlags);
    boilerGateRestore(state->schoolFlags & BasementGateOpen);
    shotgunStallRestore(state->schoolFlags & ShotgunStallOpen);
    pickupRestoreSupplies(state->schoolFlags);
    inventoryRestore(&state->inventory);
    radioSetEnabled(state->itemToggles & RadioOn);
    firearmRestore(state);
    arenaRestore(state->campaignFlags & SplitHeadCleared);
    pickupRestoreGordonKey(state->campaignFlags & GordonKeyTaken);
    churchBellRestore(state->campaignFlags & ChurchMarked);
    lockerRestore(state->lockerFlags);
    westLatchRestore(gameEvent(state, WestHallUnlatched));
    phoneRestore(gameEvent(state, PhoneCallCompleted));
    slotRestore(gameEvent(state, CardSlotInspected), gameEvent(state, PictureCardDoorOpened));
}
