#ifndef SH1_CHERYL_H
#define SH1_CHERYL_H

#include "cinematic.h"

bool cherylLoad(SceneOpen open);
void cherylUnload(void);
bool cherylStart(SceneOpen open);
bool cherylActive(void);
void cherylDraw(unsigned fog, unsigned color);

#endif
