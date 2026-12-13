// Regression fixtures for the shared firearm evaluator and its RNG sequence.
#include "combat.h"
#include <nds.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>

int sinLerp(int angle) { return lround(sin(angle*(3.141592653589793/16384))*4096); }
int cosLerp(int angle) { return sinLerp(angle+8192); }
unsigned sqrt32(unsigned value) { return (unsigned)sqrt(value); }

static bool blocked(CombatPoint from, CombatPoint to)
{
    (void)from;
    (void)to;
    return true;
}

int main(void)
{
    const CombatFirearm shotgun = {
        .range = 12*4096, .aimRange = 10*4096, .aimAngle = 569,
        .muzzleY = -5440, .muzzleAhead = 768,
        .pellets = 12, .spread = 170, .ringStep = 341, .ringAdvance = 5*341, .pelletDamage = 50
    };
    const CombatPoint actor = {0};
    const CombatCylinder target = {0, 16000, -9000, 0, 2458};
    uint32_t seed = 0;
    CombatPoint impact = {0};
    assert(combatFire(&shotgun, actor, 0, &target, NULL, &seed, &impact) == 601);
    assert(seed == 2685635028u);
    assert(impact.z > 13000 && impact.z < 16000 && impact.y < 0);
    seed = 0;
    assert(combatFire(&shotgun, actor, 0, &target, blocked, &seed, &impact) == 0);
    uint32_t missed = seed;
    seed = 0;
    assert(combatFire(&shotgun, actor, 2048, &target, NULL, &seed, &impact) == 0);
    assert(seed == missed);
    CombatFirearm manual = shotgun;
    manual.aimRange = 0;
    assert(combatFire(&shotgun, actor, 400, &target, NULL, &seed, NULL) > 0);
    assert(!combatFire(&manual, actor, 400, &target, NULL, &seed, NULL));
    assert(combatFire(&manual, actor, 0, &target, NULL, &seed, NULL) > 0);
    assert(combatRemainingHealth(601, 32) == 569);
    assert(combatRemainingHealth(50, 601) == 0);
    puts("Verified firearm hit, obstruction, miss, damage and RNG order.");
}
