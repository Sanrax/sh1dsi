#ifndef SH1_COMBAT_H
#define SH1_COMBAT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct { int x, y, z; } CombatPoint;
typedef struct { int x, z, topY, bottomY, radius; } CombatCylinder;
typedef struct {
    int damage, pushYaw;
    bool stagger, fatal;
} CombatContact;

typedef struct {
    int range, aimRange, aimAngle;
    int muzzleY, muzzleAhead;
    int pellets, spread, ringStep, ringAdvance, pelletDamage;
} CombatFirearm;

typedef bool (*CombatObstruction)(int fromX, int fromZ, int toX, int toZ);

int combatDirection(int x, int z);
int combatRemainingHealth(int health, int damage);
int combatFire(const CombatFirearm *firearm, CombatPoint actor, int yaw,
               const CombatCylinder *target, CombatObstruction blocked, uint32_t *random);

#endif
