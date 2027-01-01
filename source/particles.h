#ifndef SH1_PARTICLES_H
#define SH1_PARTICLES_H

#include "blood.h"
#include "room.h"
#include "camera.h"
#include "combat.h"
#include "lighting.h"
#include "settings.h"

// Particle_BoundaryClamp reflects snow out of a sheltered region.
// Edges in decimetres, zero for open sides.
typedef struct {
    int16_t west, east, south, north;
    uint8_t radius, height;
} SnowRegion;

void particlesPoolTick(BloodPool *pool, int dt);
void particlesDrawPool(const BloodPool *pool, RoomOrigin origin, unsigned fog, unsigned color);
void particlesBloodColor(BloodColor color);
void particlesBlood(CombatPoint hit, unsigned strength);
void particlesImpact(CombatPoint hit);
void particlesFlash(CombatPoint origin, int yaw, bool shotgun);
void particlesEnter(const RoomEnvironment *env, const SnowRegion *region);
void particlesStartSmoke(void);
void particlesDrawSmoke(unsigned elapsed, unsigned texture, unsigned palette);
void particlesDrawFire(int fireClock, int light, unsigned texture, unsigned palette);
bool particlesLoadWeather(FILE *file, unsigned slot);
void particlesStartRain(void);
typedef enum { ParticlesStill, WeatherChanged, EffectsChanged } ParticleUpdate;
ParticleUpdate particlesTick(int playerX, int playerZ);
void particlesCamera(const CameraPose *view);
void particlesDraw(const int clip[16], int horizontal, int vertical, int near, int projection,
                   const Flashlight *lamp, const PropGlow *glow, const CombatBeam *beam);

#endif
