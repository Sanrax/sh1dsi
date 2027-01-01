// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_AIR_BEHAVIOR_H
#define SH1_AIR_BEHAVIOR_H
#include "air_motion.h"
#include "combat.h"
#include "collision.h"

typedef enum { AirBlunt, AirSlash, AirBullet, AirPipeTap, AirHeavyShot } AirWeapon;

typedef struct {
    ActorMotion anim;
    CombatPoint pos, home, target, headTarget, target2;
    CombatPoint impulse;
    struct { int16_t x, y, z; } rotation, rotationSpeed;
    int state, step, health, damage, speed, fall;
    int16_t heading, bend, bendSpeed;
    int timer, floorHeight, recoil;
    int16_t recoilPitch, recoilYaw;
    int32_t flags;
    int top, bottom, radius, hitFlags;
    AirWeapon weapon;
    unsigned slot, spawnStep, mode, side, pattern;
    bool hit, down;
} AirScreamer;

typedef struct {
    CombatPoint pos;
    int top, offset, yaw, noise, aimTime;
    int radius, heading, speed;
    int height;
    bool aiming, targeted, available, dark, flashlight;
    int difficulty, dt;
} AirTarget;

typedef struct {
    unsigned detected;
    int distance, bearing, noise;
} AirPerception;

int airRandom(void);
int airDistance(const CombatPoint *from, const CombatPoint *to);
int airBearing(const CombatPoint *from, const CombatPoint *to);
int airPosture(const AirScreamer *a);
int airThreat(const AirScreamer *a, const AirTarget *p);
void airInit(AirScreamer *a, const AirTracks *tracks, CombatPoint home, int yaw,
             unsigned slot, unsigned step, int difficulty, Floor floor);
bool airKeepDefeat(const AirScreamer *a);
void airFrameFlags(AirScreamer *a, const AirTracks *tracks, Floor floor);
AirPerception airPerceive(AirScreamer *a, const AirTracks *tracks, const AirTarget *p);
#endif
