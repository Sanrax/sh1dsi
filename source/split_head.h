#ifndef SH1_SPLIT_HEAD_H
#define SH1_SPLIT_HEAD_H

#include <stdbool.h>
#include "camera.h"

bool splitHeadLoad(const char *directory);
void splitHeadTick(int playerX, int playerZ, int dt);
typedef struct {
    int damage, pushYaw;
    bool stagger, fatal;
} SplitHeadContact;
SplitHeadContact splitHeadContact(int *x, int *z);
void splitHeadShot(int x, int z, int yaw);
bool splitHeadKilled(void);
bool splitHeadCameraFocus(int x, int z, CameraFocus *focus);
void splitHeadDraw(unsigned color);

#endif
