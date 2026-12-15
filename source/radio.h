#ifndef SH1_RADIO_H
#define SH1_RADIO_H

#include <stdio.h>
#include "camera.h"

bool radioLoad(FILE *file);
bool radioEnabled(void);
bool radioActive(void);
void radioSetEnabled(bool on);
void radioSilence(void);
void radioTick(int x, int z, const CameraPose *camera, bool interior);

#endif
