#ifndef SH1_OTHERWORLD_H
#define SH1_OTHERWORLD_H

#include <stdbool.h>
#include <stdio.h>
#include "player.h"
#include "cinematic.h"

bool otherworldStartIntro(SceneOpen open);
bool otherworldIntroActive(void);
void otherworldDrawDrainWater(unsigned texture, unsigned palette, unsigned fog, unsigned frame);

#endif
