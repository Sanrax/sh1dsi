#ifndef SH1_ENEMY_H
#define SH1_ENEMY_H

#include "camera.h"
#include "combat.h"
#include "room.h"

bool enemyLoad(FILE *file, MapOverlay map);
void enemyUnload(void);
void enemyDraw(unsigned fog, unsigned color);
CombatContact enemyTick(int *x, int *z, int yaw, int health, int dt, bool struggle);
void enemySoundTick(int playerX, int playerZ, const CameraPose *view, int dt);
bool enemyGrabbed(void);
bool enemyGrabFromBehind(void);
int enemyGrabFacing(int playerYaw);
void enemyShot(const CombatFirearm *firearm, int x, int z, int yaw);
bool enemyCameraFocus(int x, int z, CameraFocus *focus);

#endif
