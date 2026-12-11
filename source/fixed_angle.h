#ifndef SH1_FIXED_ANGLE_H
#define SH1_FIXED_ANGLE_H

#ifdef ARM9
#include <nds.h>
#else
#include <math.h>
#endif

// A turn is 4096 units. Positive angles rotate from forward toward side.
static inline int fixedAngle(int side, int forward)
{
#ifdef ARM9
    unsigned x = side < 0 ? 0u-(unsigned)side : (unsigned)side;
    unsigned z = forward < 0 ? 0u-(unsigned)forward : (unsigned)forward;
    if (!(x | z)) return 0;
    int angle = x > z ? 8192-atanLerp((int64_t)z*4096/x)
                      : atanLerp((int64_t)x*4096/z);
    if (forward < 0) angle = 16384-angle;
    return (side < 0 ? -angle : angle)/8;
#else
    return (int)(atan2(side, forward)*(2048.0/3.141592653589793));
#endif
}

#endif
