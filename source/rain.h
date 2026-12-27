#ifndef SH1_RAIN_H
#define SH1_RAIN_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int16_t x, y, z, tailX, tailY, tailZ, speed;
    uint8_t state;
} Raindrop;

typedef struct {
    unsigned transition, count, accumulation, rippleShift;
    int x, z, eyeX, eyeZ, yaw;
    unsigned fraction, seed;
    bool active;
} Rain;

typedef struct {
    int x, z, eyeX, eyeZ, yaw;
} RainView;

typedef struct {
    int dt, dx, dz, mx, mz;
    unsigned spawned, random;
    bool cut;
} RainStep;

unsigned rainAdvance(Rain *rain, RainView view, RainStep *step);
void rainUpdate(Rain *rain, RainStep *step, Raindrop *drop);

#endif
