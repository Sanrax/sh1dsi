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
void firearmRestore(void);
bool firearmActive(void);
bool firearmBlasterUnlocked(void);
const CombatFirearm *firearmBeam(void);
void firearmInterrupt(void);
GunSearch firearmSearch(bool aim, bool trigger, int turn);
void firearmLock(GunSearch search, bool found, bool changed);
bool firearmTurning(int *yaw, int bearing, int dt);
const CombatFirearm *firearmTick(bool aim, bool trigger);
WeaponPose firearmPose(void);

#endif
