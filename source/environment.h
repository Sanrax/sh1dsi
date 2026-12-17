#ifndef SH1_ENVIRONMENT_H
#define SH1_ENVIRONMENT_H

#include "room.h"

enum { EnvDark = 1, EnvFlashlight = 2, EnvBrightness = 4, EnvLensFlare = 16 };
enum { LightNone, LightSpot, LightDirectional };
enum { PresetAlleyDark = 6, PresetFlash = 8, PresetLighter = 10, PresetBoilerReturn = 19 };

typedef struct {
    uint8_t id, flags, limit, light;
    int16_t spot, ambient, tint[3];  // Q12
    uint16_t fog;
    uint32_t distance;               // Q12 metres
    uint8_t color[3], snow[3], rain[3], reserved[3];
} EnvironmentPreset;

typedef struct { uint8_t off, on; } EnvironmentPair;
typedef struct {
    uint8_t overlay, flags;
    EnvironmentPair presets;
    uint8_t weather; // USA 1.1 overlay header byte 0x17.
} RoomEnvironment;

bool environmentLoad(FILE *file);
const RoomEnvironment *environmentForMap(MapOverlay map);
const EnvironmentPreset *environmentPreset(unsigned id);
unsigned environmentFogDensity(unsigned distanceQ8, unsigned depthQ8);

static inline bool environmentInterior(const RoomEnvironment *env)
{
    // MapFlag_Interior and OneActiveChunk or TwoActiveChunks.
    return (env->flags & 4) && (env->flags & 3);
}

#endif
