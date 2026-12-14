#ifndef SH1_PLAYER_HEALTH_H
#define SH1_PLAYER_HEALTH_H

#include "game_state.h"

typedef struct { uint8_t red, green, scanStep; } HealthCondition;

int playerHealth(void);
HealthCondition playerCondition(void);
void playerHealthRestore(const GameState *point);
void playerHealthSave(GameState *point);
void playerHealthTick(int dt);
void playerTakeDamage(int amount, bool fatal, MapOverlay map, int difficulty);
bool playerUseMedicine(ItemId item);

#endif
