#ifndef SH1_BOILER_RETURN_H
#define SH1_BOILER_RETURN_H

#include <stdio.h>
#include "player.h"

bool boilerReturnStart(FILE *file);
bool boilerReturnActive(void);
bool boilerReturnTick(bool skip);
CameraPose boilerReturnView(void);
void boilerReturnDrawSubtitle(int bg);
bool boilerAmbienceLoad(FILE *file);
void boilerAmbienceUnload(void);
void boilerAmbienceUpdate(void);

#endif
