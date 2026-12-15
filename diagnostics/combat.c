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

static void checkBeam(void)
{
    CombatFirearm shot = {.range=15*4096, .aimRange=10*4096, .aimAngle=569,
        .muzzleY=-4096, .pellets=1, .ringStep=4096, .pelletDamage=50};
    CombatCylinder target = {0,3*4096,-8192,0,1024};
    CombatPoint actor = {0}, from = {0,-4096,0};
    for (int tier=0; tier<3; tier++) {
        const int low[] = {43,131,218}, high[] = {56,168,562};
        shot.beam = BeamRed+tier;
        CombatBeam beam = combatTraceBeam(&shot,from,0,&target);
        assert(beam.color==shot.beam && beam.hit && beam.to.z==11264 && beam.to.y==-4096);
        uint32_t rng = 1;
        for (int i=0; i<128; i++) {
            int damage = combatFire(&shot,actor,0,&target,NULL,&rng,NULL);
            assert(damage>=low[tier] && damage<=high[tier]);
        }
        assert(!combatFire(&shot,actor,0,&target,blocked,&rng,NULL));
    }
    target.x = 4096;
    assert(combatTraceBeam(&shot,from,0,&target).hit);
    shot.aimRange = 0;
    assert(!combatTraceBeam(&shot,from,0,&target).hit);
    CombatBeam empty = combatTraceBeam(&shot,from,0,NULL);
    assert(!empty.hit && empty.to.z==shot.range);
}

static void checkPoweredSweep(void)
{
    CombatPoint hand = {0,-4096,0};
    CombatAim aim = combatAimAt(hand,(CombatPoint){0,-4096,4096});
    CombatCylinder target = {0,3200,-8192,0,512};
    uint32_t seed = 19;
    for (int drill=0; drill<2; drill++) {
        CombatMelee attack = {drill ? 2457 : 409,4096,200,584,drill ? 597 : 599,
                              {2048,2048,drill ? 1228 : 1638},true};
        CombatSwing swing = {0}, occluded = {0};
        int total = 0;
        for (int t=attack.first*4096; t<=attack.last*4096; t+=1024) {
            total += combatMelee(&attack,&swing,t,aim,&target,NULL,&seed).damage;
            assert(!combatMelee(&attack,&occluded,t,aim,&target,blocked,&seed).damage);
        }
        assert(total > 170*4096 && total <= 225*4096);
        assert(!combatMelee(&attack,&swing,attack.last*4096,aim,&target,NULL,&seed).damage);
    }
}

int main(void)
{
    checkPoweredSweep();
    checkBeam();
    unsigned pressure = 0;
    CombatContact push = combatPressure(160,0,&pressure);
    assert(push.stagger && !push.knockdown && push.pushYaw == 1024 && push.damage == 4096);
    for (unsigned i=1; i<112; i++) push = combatPressure(160,0,&pressure);
    assert(pressure == 7168 && !push.knockdown);
    push = combatPressure(0,-160,&pressure);
    assert(push.pushYaw == 2048 && push.knockdown);
    assert(!combatPressure(47,-47,&pressure).stagger && !pressure);
    push = combatPressure(-176,0,&pressure);
    assert(push.damage == 81*64 && push.pushYaw == 3072);
    push = combatPressure(-192,0,&pressure);
    assert(push.damage == 100*4 && !push.knockdown);
    push = combatPressure(INT32_MIN,INT32_MAX,&pressure);
    assert(push.knockdown && push.pushYaw == 3584);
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
    // A 45 degree crossing used to stop below the target because the
    // horizontal component stayed at full speed when elevation changed.
    CombatFirearm probe = {.range=6*4096, .aimRange=6*4096, .aimAngle=512,
                           .pelletDamage=10, .pellets=1};
    for (int side=-1; side<=1; side+=2) {
        CombatCylinder high = {0,3*4096,side*3*4096-512,side*3*4096+512,512};
        assert(combatFire(&probe, actor, 0, &high, NULL, &seed, &impact)>0);
        assert(impact.y>=high.topY && impact.y<=high.bottomY);
        assert(impact.z>=high.z-high.radius && impact.z<=high.z+high.radius);
        assert(!combatFire(&probe, actor, 0, &high, blocked, &seed, NULL));
        probe.range = 3*4096;
        assert(!combatFire(&probe, actor, 0, &high, NULL, &seed, NULL));
        probe.range = 6*4096;
        high.z=0;
        assert(combatFire(&probe, actor, 0, &high, NULL, &seed, &impact)>0);
        assert(impact.z==0 && impact.y==side*(3*4096-512));
    }
    CombatFirearm single = {.range=15*4096, .aimRange=10*4096, .aimAngle=569,
                            .pelletDamage=350, .pellets=1, .spread=34, .ringStep=4096};
    CombatCylinder narrow = {0,7*4096,-256,256,256};
    unsigned hits[4] = {0};
    for (unsigned mode=0; mode<4; mode++) {
        single.aimTicks = mode==1 ? 120 : 5;
        single.dark = mode==2;
        narrow.z = (mode==3 ? 2 : 7)*4096;
        for (unsigned trial=0; trial<1024; trial++) {
            seed = trial*3343;
            hits[mode] += combatFire(&single, actor, 0, &narrow, NULL, &seed, &impact)>0;
        }
    }
    assert(hits[2]<hits[0] && hits[0]<hits[1] && hits[3]==1024);
    puts("Verified level and vertical contacts, obstruction, range, misses, damage and RNG order.");
}
