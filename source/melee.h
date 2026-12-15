#ifndef SH1_MELEE_H
#define SH1_MELEE_H

#include <stdio.h>
#include "weapon.h"

const WeaponModel *meleeModel(ItemId item);
bool meleeLoad(FILE *file, unsigned lastFrame);
void meleeInterrupt(void);
bool meleeActive(void);
bool meleeAttacking(void);
bool meleeFullBody(void);
int meleeAttackSpeed(int speed, int dt);
const MeleeStrike *meleeTick(bool ready, bool action, bool moving, int walk);
WeaponPose meleePose(void);

#endif
