#ifndef SH1_PARTICLES_H
#define SH1_PARTICLES_H

#include "camera.h"
#include "environment.h"

// Particle_BoundaryClamp reflects snow out of a sheltered region.
// Edges in decimetres, zero for open sides.
typedef struct {
    int16_t west, east, south, north;
    uint8_t radius, height;
} SnowRegion;

void particlesEnter(const RoomEnvironment *env, const SnowRegion *region);
void particlesStartSmoke(void);
void particlesDrawSmoke(unsigned elapsed, unsigned texture, unsigned palette);
void particlesDrawFire(int fireClock, int light, unsigned texture, unsigned palette);
bool particlesTick(void);
void particlesCamera(const CameraPose *view);
void particlesDraw(const int clip[16], int horizontal, int vertical, int near, int projection);

#endif
