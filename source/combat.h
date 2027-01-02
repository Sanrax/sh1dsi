#ifndef SH1_COMBAT_H
#define SH1_COMBAT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { HitBlunt, HitSlash, HitBullet, HitPipeTap, HitHeavyShot } EnemyImpact;
typedef enum { GunNone, GunRaise, GunTrigger, GunTrack, GunLeft, GunRight, GunAttack } GunSearch;

typedef struct { int x, y, z; } CombatPoint;
typedef enum { BeamNone, BeamRed, BeamYellow, BeamGreen } BeamColor;
typedef struct {
    CombatPoint from, to;
    BeamColor color;
    bool hit;
} CombatBeam;
typedef struct { int x, z, topY, bottomY, radius; } CombatCylinder;
typedef struct {
    int damage, pushYaw;
    bool stagger, fatal, knockdown, feet;
    CombatPoint impulse;
} CombatContact;

typedef struct {
    int range, aimRange, aimAngle;
    int muzzleY, muzzleAhead;
    int pellets, spread, ringStep, ringAdvance, pelletDamage, blood;
    unsigned aimTicks;
    BeamColor beam;
    bool dark;
    int shock;
    bool heavy;
} CombatFirearm;

typedef struct {
    int rangeMin, rangeMax, damage;
    int first, last; // Attack window in whole animation keys.
    CombatPoint size;
    bool slash;
    int shock;
} CombatMelee;
typedef struct {
    CombatMelee attack;
    int frame;
    int16_t tip[3];
    unsigned blood;
    bool start, finisher, pipeTap;
} MeleeStrike;

typedef struct { CombatPoint origin; int yaw, pitch; } CombatAim;
typedef struct {
    CombatAim previous;
    int checkedUntil;
    bool active, finished;
} CombatSwing;
typedef bool (*CombatObstruction)(CombatPoint from, CombatPoint to);

static inline CombatPoint combatCylinderCenter(const CombatCylinder *target)
{
    return (CombatPoint){target->x, (target->topY+target->bottomY)/2, target->z};
}

int combatDirection(int x, int z);
CombatContact combatPressure(int x, int z, unsigned *accumulated);
int combatRemainingHealth(int health, int damage);
CombatBeam combatTraceBeam(const CombatFirearm *shot, CombatPoint from, int yaw,
                           const CombatCylinder *target);
typedef struct {
    CombatAim aim;
    int distanceSquared; // Q12, negative for a free shot.
    bool down;
} CombatShot;
CombatShot combatShot(const CombatFirearm *firearm, CombatPoint actor, int yaw,
                      const CombatCylinder *target, CombatObstruction blocked);
bool combatVolley(const CombatFirearm *firearm, CombatShot shot, const CombatCylinder *bodies,
                  unsigned count, CombatContact *contacts, CombatObstruction blocked, uint32_t *random, CombatPoint *impact);
CombatContact combatGunshot(const CombatFirearm *firearm, CombatPoint actor, int yaw,
                            const CombatCylinder *target, CombatObstruction blocked, uint32_t *random, CombatPoint *impact);
int combatFire(const CombatFirearm *firearm, CombatPoint actor, int yaw,
               const CombatCylinder *target, CombatObstruction blocked, uint32_t *random, CombatPoint *impact);
CombatAim combatAimAt(CombatPoint origin, CombatPoint tip);
CombatContact combatMelee(const CombatMelee *attack, CombatSwing *swing, int animationTime, CombatAim aim,
                         const CombatCylinder *target, CombatObstruction blocked, uint32_t *random);

#endif
