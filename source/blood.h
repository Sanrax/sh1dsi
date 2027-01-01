// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_BLOOD_H
#define SH1_BLOOD_H

#include <stdio.h>
#include "combat.h"

typedef struct {
    CombatPoint point;
    int age;
    uint8_t tile, extent, radius;
} BloodSpot;

typedef struct {
    BloodSpot spots[3];
    unsigned count;
} BloodPool;

bool bloodLoad(FILE *file);
void bloodStart(BloodPool *pool, unsigned status, CombatPoint point, int yaw);
void bloodAdvance(BloodPool *pool, int dt, bool rain);

#endif
