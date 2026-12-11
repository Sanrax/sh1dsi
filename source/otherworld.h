#ifndef SH1_OTHERWORLD_H
#define SH1_OTHERWORLD_H

#include <stdbool.h>
#include <stdio.h>
#include "player.h"

bool otherworldLoadIntro(FILE *file, bool loadVoices);
void otherworldStartIntro(void);
bool otherworldIntroActive(void);
void otherworldCancelIntro(void);
bool otherworldTickIntro(bool skip);
void otherworldDrawSubtitle(int bg);
CameraPose otherworldIntroView(void);
int otherworldIntroProjection(void);
void otherworldDrawDrainWater(unsigned texture, unsigned palette, unsigned fog, unsigned frame);

#endif
