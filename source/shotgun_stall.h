#ifndef SH1_SHOTGUN_STALL_H
#define SH1_SHOTGUN_STALL_H
#include "player.h"

bool shotgunStallStart(const char *dir);
bool shotgunStallActive(void);
void shotgunStallCancel(void);
bool shotgunStallTick(void);
bool shotgunStallView(CameraPose *view);
int shotgunStallAngle(void);
bool shotgunStallOpened(void);
void shotgunStallRestore(bool open);

#endif
