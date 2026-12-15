#ifndef SH1_FIREARM_H
#define SH1_FIREARM_H

#include <stdio.h>
#include "weapon.h"

const WeaponModel *firearmModel(ItemId weapon);
ItemId firearmForItem(ItemId item);
ItemId firearmAmmunition(ItemId weapon);
unsigned firearmLoaded(ItemId weapon);
bool firearmCanReload(ItemId weapon);
bool firearmReload(ItemId weapon);
bool firearmLoad(FILE *file, unsigned lastFrame);
void firearmCollect(ItemId weapon);
void firearmSave(GameState *point);
void firearmRestore(const GameState *point);
bool firearmActive(void);
bool firearmBlasterUnlocked(void);
const CombatFirearm *firearmBeam(void);
void firearmInterrupt(void);
const CombatFirearm *firearmTick(bool aim, bool trigger);
WeaponPose firearmPose(void);

#endif
