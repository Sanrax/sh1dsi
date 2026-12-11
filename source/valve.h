#ifndef SH1_VALVE_H
#define SH1_VALVE_H
#include "player.h"

typedef enum { ValveCreak, ValveClick, ValveStartWater, ValveStopWater } ValveSound;

bool roofValveAvailable(void);
bool roofValveStart(const char *dir);
bool roofValveActive(void);
void roofValveCancel(void);
bool roofValveTick(unsigned pressed, void (*sound)(ValveSound));
bool roofValveView(CameraPose *camera);
int roofValveBorder(void);
bool roofValveHidePlayer(void);
int roofValveAngle(void);
unsigned roofValveVolume(void);
void roofValveDrawPrompt(int bg);
void roofValveDrawWater(unsigned texture, unsigned palette, unsigned fog);

#endif
