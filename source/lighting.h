#ifndef SH1_LIGHTING_H
#define SH1_LIGHTING_H

#include "environment.h"
#include "room_prop.h"
#include <stdint.h>

typedef struct {
    int16_t x, y, z;
    uint8_t u, v;
} RoomVertex;

typedef struct {
    int16_t x, y, z;
    int8_t nx, ny, nz;
    uint8_t state;
} LitPoint;

typedef struct {
    uint16_t point;
    uint8_t u, v;
} LitCorner;

typedef struct {
    int x, y, z;       // Room-local PS1 Q8 coordinates.
    int dx, dy, dz;    // Q12 beam direction.
} Flashlight;

bool lightingEnter(MapOverlay map, EnvironmentPair override, const int16_t origin[3]);
void lightingReset(bool on);
void lightingScenePalette(uint16_t *palette, unsigned count);
bool lightingInterior(void);
bool lightingBrightness(void);
bool lightingDark(void);
bool lightingAllowsFlashlight(void);
void lightingOverride(EnvironmentPair pair);
void lightingTransition(EnvironmentPair pair, unsigned fraction);
void lightingFlash(void);
bool lightingTick(bool toggle);
bool lightingEnabled(void);
unsigned lightingFlarePower(void);
void lightingEnableFlashlight(void);
void lightingExtinguishFlashlight(void);
void lightingSetBrightness(unsigned level);
bool lightingInitBorders(void);
void lightingFieldScreen(bool active, unsigned shade);
bool lightingCanCapture(void);
void lightingCaptureBegin(void);
void lightingCaptureEnd(void);
void lightingScreen(bool enabled);
unsigned lightingPrepare(int pointIntensity, bool blackBackdrop, unsigned roadLight);
uint16_t lightingRainColor(unsigned depth, unsigned splash);
uint16_t lightingInsectColor(void);
uint16_t lightingSnowColor(void);
uint16_t lightingAmbientColor(void);
// Sample in room-local PS1 Q8 with a 12-bit heading.
uint16_t lightingActorColor(const Flashlight *lamp, int x, int y, int z, int yaw);
void lightingShade(const LitPoint *points, uint16_t *colors, unsigned count,
                   const Flashlight *lamp, unsigned positionShift);
void lightingShadeProp(const LitPoint *points, uint16_t *colors, unsigned count,
                       const Flashlight *lamp, unsigned positionShift, const PropPose *pose,
                       bool itemPalette);

#endif
