#ifndef SH1_LOCKER_BODY_H
#define SH1_LOCKER_BODY_H

#include "player.h"

bool lockerBodyLoad(FILE *file);
void lockerBodyUnload(void);
bool lockerBodyStart(void);
bool lockerBodyActive(void);
bool lockerBodyTick(void);
bool lockerBodyView(CameraPose *view);
int lockerBodyDoorAngle(void);
void lockerBodyDraw(unsigned fog, const Flashlight *lamp);

#endif
