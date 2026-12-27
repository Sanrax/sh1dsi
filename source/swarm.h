#ifndef SH1_SWARM_H
#define SH1_SWARM_H

#include "camera.h"

enum { InsectsPerGroup = 20, GroundCount = 3*InsectsPerGroup, InsectCount = GroundCount+InsectsPerGroup };

typedef struct {
    CameraVector position;
    int16_t dx, dy, dz;
    uint8_t mode, age;
} Insect;

typedef struct {
    CameraVector centers[4];
    Insect insects[InsectCount];
    unsigned seed;
} Swarm;

void swarmStart(Swarm *s);
bool swarmNear(const Swarm *s, int x, int z);
void swarmStep(Swarm *s, int dt, int x, int z, const CameraVector *handQ8);

#endif
