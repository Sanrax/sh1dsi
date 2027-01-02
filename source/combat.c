// SPDX-License-Identifier: GPL-3.0-only
// Weapon hit detection and damage adapted from the original character combat code.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "combat.h"
#include "field_random.h"
#include "fixed_angle.h"

int combatDirection(int x, int z)
{
    return fixedAngle(x, z) & 4095;
}

int combatRemainingHealth(int health, int damage)
{
    return damage >= health ? 0 : health-damage;
}

// MAP1_S05 squares each signed correction before measuring the force.
// Cap the input to the existing 96-unit limit for deep overlaps.
static int pressureAxis(int delta)
{
    unsigned value = delta < 0 ? 0u-(unsigned)delta : (unsigned)delta;
    if (value <= 32) return 0;
    value = (value-32) >> 4;
    int magnitude = value > 96 ? 96 : (int)value;
    return delta < 0 ? -magnitude*magnitude : magnitude*magnitude;
}

CombatContact combatPressure(int x, int z, unsigned *accumulated)
{
    int dx = pressureAxis(x), dz = pressureAxis(z);
    unsigned square = dx*dx+dz*dz;
    if (!square) {
        *accumulated = 0;
        return (CombatContact){0};
    }
    unsigned force = sqrt32(square);
    // Only the comparison with 1.75 Q12 matters after crossing it.
    if (*accumulated <= 7168) *accumulated += force;
    CombatContact hit = {.damage = force*(square > 7168 ? 4 : 64), .stagger = square > 3072};
    if (hit.stagger) {
        hit.pushYaw = combatDirection(dx,dz);
        hit.knockdown = *accumulated > 7168;
    }
    return hit;
}

static unsigned randomQ12(uint32_t *state)
{
    return fieldRandomNext(state) >> 20;
}

// Intersect the horizontal disc and the vertical interval using the
// same distance along the 3D ray. In particular, a vertical ray never
// leaves the disc when its origin lies inside it.
static int rayContact(CombatPoint muzzle, const CombatCylinder *target, int sine, int cosine,
                      int horizontal, int rise, int range)
{
    int dx = (target->x-muzzle.x)/16, dz = (target->z-muzzle.z)/16;
    int center = (dx*sine+dz*cosine) >> 8;
    int lateral = abs((dx*cosine-dz*sine) >> 8);
    int radius = target->radius;
    if (lateral >= radius) return -1;
    if (horizontal < 0) {
        horizontal = -horizontal;
        center = -center;
    }
    int halfWidth = sqrt32(radius*radius-lateral*lateral);
    int near = center-halfWidth, far = center+halfWidth;
    if (far < 0 || near > (range*horizontal >> 12)) return -1;
    int along = near > 0 ? (near*4096+horizontal-1)/horizontal : 0;
    int y = muzzle.y+((along*rise) >> 12);
    if (y < target->topY || y > target->bottomY) {
        if (y < target->topY ? rise <= 0 : rise >= 0) return -1;
        int cap = y < target->topY ? target->topY : target->bottomY;
        along = (abs(cap-muzzle.y)*4096+abs(rise)-1)/abs(rise);
        if (along > range || (along*horizontal >> 12) > far) return -1;
    }
    return along;
}

// A visual trace must not consume combat RNG or apply a hit on render frames.
CombatBeam combatTraceBeam(const CombatFirearm *shot, CombatPoint from, int yaw,
                           const CombatCylinder *target)
{
    int pitch = 0;
    if (target && shot->aimRange) {
        CombatPoint center = combatCylinderCenter(target);
        int dx = (center.x-from.x)/16, dz = (center.z-from.z)/16;
        int distance = sqrt32(dx*dx+dz*dz)*16;
        int heading = combatDirection(dx,dz);
        if (distance < shot->aimRange && abs(((heading-yaw+2048)&4095)-2048) <= shot->aimAngle) {
            yaw = heading;
            pitch = combatDirection(center.y-from.y, distance);
        }
    }
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    int horizontal = cosLerp(pitch*8), rise = sinLerp(pitch*8);
    int contact = target ? rayContact(from,target,sine,cosine,horizontal,rise,shot->range) : -1;
    int along = contact < 0 ? shot->range : contact;
    int planar = along*horizontal >> 12;
    CombatPoint to = {from.x+((planar*sine)>>12), from.y+((along*rise)>>12),
                      from.z+((planar*cosine)>>12)};
    return (CombatBeam){from,to,shot->beam,contact>=0};
}

CombatShot combatShot(const CombatFirearm *firearm, CombatPoint actor, int yaw,
                      const CombatCylinder *target, CombatObstruction blocked)
{
    CombatPoint muzzle = {actor.x,actor.y+firearm->muzzleY,actor.z};
    int pitch = 1024, square = -1;
    if (target && firearm->aimRange) {
        int dx = (target->x-actor.x)/16, dz = (target->z-actor.z)/16;
        int distance = sqrt32(dx*dx+dz*dz)*16;
        int angle = combatDirection(dx,dz);
        CombatPoint center = combatCylinderCenter(target);
        if (distance < firearm->aimRange && abs(((angle-yaw+2048)&4095)-2048) <= firearm->aimAngle &&
            (!blocked || !blocked(muzzle,center))) {
            yaw = angle;
            pitch = 1024-combatDirection(center.y-muzzle.y,distance-firearm->muzzleAhead);
            int dy = (target->bottomY-actor.y)/16;
            int distanceQ8 = sqrt32(dx*dx+dy*dy+dz*dz);
            square = (distanceQ8*distanceQ8)>>4;
        }
    }
    muzzle.x += (sinLerp(yaw*8)*firearm->muzzleAhead)>>12;
    muzzle.z += (cosLerp(yaw*8)*firearm->muzzleAhead)>>12;
    return (CombatShot){{muzzle,yaw,pitch},square,false};
}

// Combat_AttackUpdate traces every pellet against all bodies. The lock
// supplies aim and spread, but a nearer actor can intercept the shot.
bool combatVolley(const CombatFirearm *firearm, CombatShot shot, const CombatCylinder *bodies,
                  unsigned count, CombatContact *contacts, CombatObstruction blocked, uint32_t *random, CombatPoint *impact)
{
    CombatPoint muzzle = shot.aim.origin;
    for (unsigned i = 0; i < count; i++) contacts[i] = (CombatContact){0};
    int spread = firearm->spread;
    if (firearm->pellets == 1) {
        // The single-ray branch uses the time spent in Harry's current
        // aim/attack, then the environment and the locked target distance.
        unsigned ticks = firearm->aimTicks;
        if (ticks < 30) ticks = 30;
        if (ticks > 120) ticks = 120;
        spread = spread*(135-ticks)/60;
        if (spread > 170) spread = 170;
        if (firearm->dark) spread = (spread+170)/2;
        int square = shot.distanceSquared;
        if (square >= 0 && shot.down) {
            int scale = square-2048;
            if (scale < 0) spread = 0;
            else if (scale < 16*4096) spread = (spread*(scale/16))>>12;
        }
        if (!firearm->dark && square >= 0) {
            int dist = sqrt32((unsigned)square*4096);
            if (dist <= 2*4096) spread = 0;
            else if (dist <= firearm->range/3) spread -= spread/2;
        }
        spread = (spread*randomQ12(random)) >> 12;
    }
    bool hitAny = false;
    for (int pellet = 0; pellet < firearm->pellets; pellet++) {
        int offset = (spread*randomQ12(random)) >> 12;
        int ring = pellet*firearm->ringAdvance+((firearm->ringStep*((int)randomQ12(random)-2048)) >> 12);
        int heading = shot.aim.yaw+((offset*sinLerp(ring*8)) >> 12);
        int elevation = shot.aim.pitch+((offset*cosLerp(ring*8)) >> 12);
        int sine = sinLerp(heading*8), cosine = cosLerp(heading*8);
        int horizontal = sinLerp(elevation*8), rise = cosLerp(elevation*8);
        int along = firearm->range+1;
        CombatContact *contact = NULL;
        for (unsigned i = 0; i < count; i++) {
            if (!bodies[i].radius) continue;
            int distance = rayContact(muzzle,&bodies[i],sine,cosine,horizontal,rise,firearm->range);
            if (distance < 0 || distance >= along) continue;
            contact = &contacts[i];
            along = distance;
        }
        if (!contact) continue;
        int planar = along*horizontal >> 12;
        CombatPoint hit = {muzzle.x+((planar*sine) >> 12), muzzle.y+((along*rise) >> 12),
                           muzzle.z+((planar*cosine) >> 12)};
        if (blocked && blocked(muzzle, hit)) continue;
        if (!hitAny && impact) *impact = hit;
        hitAny = true;
        // Combat_HitApply explicitly zeros the shotgun's push vector.
        if (firearm->pellets == 1 && firearm->shock) {
            contact->impulse.x = firearm->shock*((sine*horizontal)>>12)>>12;
            contact->impulse.y = firearm->shock*rise>>12;
            contact->impulse.z = firearm->shock*((cosine*horizontal)>>12)>>12;
        }
        // Each hit varies between 87.5 and 112.5 percent of the base damage.
        // Combat_HitApply scales Hyper Blaster damage before normal variation.
        unsigned damage = firearm->pelletDamage;
        if (firearm->beam == BeamYellow) damage *= 3;
        if (firearm->beam == BeamGreen) {
            unsigned base = (damage*4096+50*randomQ12(random))*5;
            contact->damage += (uint64_t)base*(18432-randomQ12(random)) >> 14;
        } else contact->damage += damage*(18432-randomQ12(random))/4;
    }
    return hitAny;
}

CombatContact combatGunshot(const CombatFirearm *firearm, CombatPoint actor, int yaw,
                            const CombatCylinder *target, CombatObstruction blocked, uint32_t *random, CombatPoint *impact)
{
    CombatShot shot = combatShot(firearm,actor,yaw,target,blocked);
    CombatContact contact;
    combatVolley(firearm,shot,target,1,&contact,blocked,random,impact);
    return contact;
}

int combatFire(const CombatFirearm *firearm, CombatPoint actor, int yaw,
               const CombatCylinder *target, CombatObstruction blocked, uint32_t *random, CombatPoint *impact)
{
    return combatGunshot(firearm,actor,yaw,target,blocked,random,impact).damage >> 12;
}

CombatAim combatAimAt(CombatPoint origin, CombatPoint tip)
{
    int xQ6 = (origin.x-tip.x)>>6, zQ6 = (origin.z-tip.z)>>6;
    int horizontal = 64*sqrt32(xQ6*xQ6+zQ6*zQ6);
    return (CombatAim){origin, combatDirection(tip.x-origin.x,tip.z-origin.z),
                       combatDirection(horizontal,tip.y-origin.y)};
}

static CombatPoint aimDirection(int yaw, int pitch)
{
    int vertical = cosLerp(pitch*8), horizontal = sinLerp(pitch*8);
    return (CombatPoint){(horizontal*sinLerp(yaw*8))>>12, vertical, (horizontal*cosLerp(yaw*8))>>12};
}

static CombatPoint quarterStep(CombatPoint prev, CombatPoint aim, int weight)
{
    return (CombatPoint){(prev.x*(4-weight)+aim.x*weight)/4,
                         (prev.y*(4-weight)+aim.y*weight)/4,
                         (prev.z*(4-weight)+aim.z*weight)/4};
}

typedef struct { int min, max; } HitSpan;

static HitSpan hitSpan(int extent, int size)
{
    HitSpan span = {extent < 0 ? extent : 0, extent > 0 ? extent : 0};
    if (span.max-span.min < size) {
        span.min -= size/2;
        span.max += size/2;
    }
    return span;
}

static int outsideSpan(int pos, HitSpan span)
{
    if (pos < span.min) return span.min-pos;
    return pos > span.max ? pos-span.max : 0;
}

static bool meleeOverlap(const CombatMelee *attack, CombatPoint start, CombatPoint line, int yaw,
                         const CombatCylinder *target)
{
    HitSpan y = hitSpan(line.y, attack->size.y);
    if (target->bottomY < start.y+y.min || target->topY > start.y+y.max) return false;
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    int dx = target->x-start.x, dz = target->z-start.z;
    HitSpan x = hitSpan((line.x*cosine>>12)-(line.z*sine>>12), attack->size.x);
    HitSpan z = hitSpan((line.x*sine>>12)+(line.z*cosine>>12), attack->size.z);
    int outsideX = outsideSpan((dx*cosine>>12)-(dz*sine>>12), x);
    int outsideZ = outsideSpan((dx*sine>>12)+(dz*cosine>>12), z);
    int radius = target->radius;
    if (!outsideX) return outsideZ <= radius;
    if (!outsideZ) return outsideX <= radius;
    return (outsideX*outsideX>>12)+(outsideZ*outsideZ>>12) <= (radius*radius>>12);
}

// Combat_HitApply normalizes the current tip relative to prevOrigin.
// Math_SquareRootQ12 indexes SQRT[0..191] with the leading eight bits.
// USA 1.1 BODYPROG 0x800AFFCC equals isqrt((index+64)<<18) throughout.
static void meleeImpulse(CombatPoint *push, int x, int y, int z, int shock)
{
    unsigned square = ((int64_t)x*x>>12) + ((int64_t)y*y>>12) + ((int64_t)z*z>>12);
    if (square) {
        int shift = (__builtin_clz(square)&30)-24;
        unsigned index = shift >= 0 ? square<<shift : square>>-shift;
        int root = sqrt32(index<<18);
        shift = (shift+6)/2;
        int length = shift >= 0 ? root>>shift : root<<-shift;
        if (length >= 64) {
            int scale = 16777216/length;
            x = (int64_t)x*scale>>12;
            y = (int64_t)y*scale>>12;
            z = (int64_t)z*scale>>12;
        }
    }
    push->x += shock*x>>12;
    push->y += shock*y>>12;
    push->z += shock*z>>12;
}

CombatContact combatMelee(const CombatMelee *attack, CombatSwing *swing, int animationTime, CombatAim aim,
                         const CombatCylinder *target, CombatObstruction blocked, uint32_t *random)
{
    CombatContact hit = {0};
    int first = attack->first*4096, last = attack->last*4096;
    if (animationTime < first || swing->finished) return hit;
    int time = animationTime < last ? animationTime : last;
    CombatAim previous = swing->active ? swing->previous : aim;
    int checked = swing->active ? swing->checkedUntil : first;
    int scale = attack->slash ? (time-checked)/((attack->last-attack->first)*4) : 4096;
    *swing = (CombatSwing){aim, time, true, time == last};

    int dx = target->x-aim.origin.x, dz = target->z-aim.origin.z;
    const int limit = 3*4096;
    if (abs(dx) > limit || abs(dz) > limit || dx*dx+dz*dz > limit*limit) return hit;
    if (blocked) {
        int heading = combatDirection(dx, dz)*8;
        int height = aim.origin.y;
        if (height < target->topY) height = target->topY;
        if (height > target->bottomY) height = target->bottomY;
        CombatPoint contact = {target->x-(target->radius*sinLerp(heading)>>12), height,
                               target->z-(target->radius*cosLerp(heading)>>12)};
        if (blocked(aim.origin, contact)) return hit;
    }

    CombatPoint prevDir = aimDirection(previous.yaw, previous.pitch);
    CombatPoint curDir = aimDirection(aim.yaw, aim.pitch);
    int width = attack->rangeMax-attack->rangeMin;
    int pushX = 0, pushZ = 0;
    // Sample the swing in chronological order. A grab stops at the first hit.
    for (int weight = 1; weight <= 4; weight++) {
        CombatPoint dir = quarterStep(prevDir, curDir, weight);
        int yaw = combatDirection(dir.x, dir.z);
        int pitch = combatDirection(sqrt32(dir.x*dir.x+dir.z*dir.z), dir.y);
        dir = aimDirection(yaw, pitch);
        CombatPoint origin = quarterStep(previous.origin, aim.origin, weight);
        CombatPoint start = {origin.x+(attack->rangeMin*dir.x>>12),
                             origin.y+(attack->rangeMin*dir.y>>12),
                             origin.z+(attack->rangeMin*dir.z>>12)};
        CombatPoint line = {width*dir.x>>12, width*dir.y>>12, width*dir.z>>12};
        if (!meleeOverlap(attack, start, line, yaw, target)) continue;
        int damage = attack->damage*((18432-(int)randomQ12(random))/4);
        hit.damage += ((int64_t)damage*scale)>>12;
        hit.stagger = true;
        int x = start.x+line.x-previous.origin.x, z = start.z+line.z-previous.origin.z;
        pushX += x;
        pushZ += z;
        int shock = attack->shock*scale>>12;
        if (shock) meleeImpulse(&hit.impulse,x,start.y+line.y-previous.origin.y,z,shock);
        if (!attack->slash) {
            swing->finished = true;
            break;
        }
    }
    if (hit.stagger) hit.pushYaw = combatDirection(pushX, pushZ);
    return hit;
}
