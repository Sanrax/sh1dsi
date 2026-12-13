#ifndef SH1_FIREARM_H
#define SH1_FIREARM_H

#include "combat.h"
#include <stdbool.h>
#include <stdint.h>
#include "game_state.h"

typedef struct {
    const int8_t *first, *next;
    int fraction, weight;
} FirearmPose;

bool firearmLoad(const char *dir, ItemId weapon);
void firearmCollect(ItemId weapon);
ItemId firearmEquipped(void);
bool firearmToggleEquip(ItemId weapon);
ItemId firearmForItem(ItemId item);
ItemId firearmAmmunition(ItemId weapon);
unsigned firearmLoaded(ItemId weapon);
bool firearmCanReload(ItemId weapon);
bool firearmReload(ItemId weapon);
void firearmSave(GameState *point);
void firearmRestore(const GameState *point);
bool firearmActive(void);
bool firearmVisible(void);
void firearmInterrupt(void);
bool firearmReadyInput(bool available, bool toggle, bool held, bool pressed);
const CombatFirearm *firearmTick(bool aim, bool trigger);
FirearmPose firearmPose(void);
void firearmDraw(unsigned firstPalette, unsigned fog);


#endif
