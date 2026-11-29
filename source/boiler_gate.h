#ifndef SH1_BOILER_GATE_H
#define SH1_BOILER_GATE_H
#include "player.h"

bool boilerGateLoad(FILE *file);
void boilerGateUnload(void);
bool boilerGateActive(void);
bool boilerGateStart(unsigned valve);
bool boilerGateTick(unsigned pressed);
void boilerGateDrawPrompt(int bg);
bool boilerGateView(CameraPose *view);
unsigned boilerGateAngle(unsigned leaf);
bool boilerGateOpened(void);
void boilerGateRestore(bool open);

#endif
