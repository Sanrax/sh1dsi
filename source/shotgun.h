#ifndef SH1_SHOTGUN_H
#define SH1_SHOTGUN_H

#include <stdbool.h>
#include <stdint.h>
#include "checkpoint.h"

typedef struct {
    const int8_t *first, *next;
    int fraction, weight;
} ShotgunPose;

bool shotgunLoad(const char *dir);
void shotgunCollect(bool weapon);
void shotgunSave(Checkpoint *point);
void shotgunRestore(const Checkpoint *point);
bool shotgunActive(void);
void shotgunInterrupt(void);
bool shotgunTick(bool aim, bool trigger);
ShotgunPose shotgunPose(void);
void shotgunDraw(unsigned firstPalette, unsigned fog);

#endif
