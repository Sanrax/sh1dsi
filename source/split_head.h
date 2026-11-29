#ifndef SH1_SPLIT_HEAD_H
#define SH1_SPLIT_HEAD_H

#include <stdbool.h>

bool splitHeadLoad(const char *directory);
void splitHeadTick(int playerX, int playerZ, int dt);
void splitHeadBumpPlayer(int *x, int *z);
void splitHeadShot(int x, int z, int yaw);
void splitHeadDraw(unsigned color);

#endif
