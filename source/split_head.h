#ifndef SH1_SPLIT_HEAD_H
#define SH1_SPLIT_HEAD_H

#include <stdbool.h>
#include "camera.h"
#include "combat.h"

bool splitHeadLoad(const char *directory);
void splitHeadUnload(void);
void splitHeadTick(int playerX, int playerZ, int dt);
CombatContact splitHeadContact(int *x, int *z);
bool splitHeadMelee(const MeleeStrike *strike, CombatAim aim, int x, int z, CombatPoint *impact);
bool splitHeadShotTarget(const CombatFirearm *firearm, int x, int z, CombatCylinder *target, bool *vulnerable);
bool splitHeadShot(const CombatFirearm *firearm, int x, int z, int yaw, CombatPoint *impact);
bool splitHeadKilled(void);
bool splitHeadEnraged(void);
bool splitHeadCameraFocus(int x, int z, CameraFocus *focus);
void splitHeadDraw(void);

#endif
