// SPDX-License-Identifier: GPL-3.0-only
// Firearm spread and damage adapted from the original character combat code.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <math.h>
#include <stdlib.h>
#include "combat.h"

int combatDirection(int x, int z)
{
    return (int)(atan2f(x,z)*(4096.0f/(2*3.141592653589793f))) & 4095;
}

int combatRemainingHealth(int health, int damage)
{
    return damage >= health ? 0 : health-damage;
}

static unsigned randomQ12(uint32_t *state)
{
    *state = *state*1664525u+1013904223u;
    return *state >> 20;
}

static int rayContact(CombatPoint muzzle, const CombatCylinder *target, int sine, int cosine, int rise)
{
    int dx = (target->x-muzzle.x)/16, dz = (target->z-muzzle.z)/16;
    int center = (dx*sine+dz*cosine) >> 8;
    int lateral = abs((dx*cosine-dz*sine) >> 8);
    int radius = target->radius;
    if (center <= 0 || lateral >= radius) return -1;
    int halfWidth = sqrt32(radius*radius-lateral*lateral);
    int near = center-halfWidth, far = center+halfWidth;
    int along = near < 0 ? 0 : near;
    int y = muzzle.y+((along*rise) >> 12);
    if (y < target->topY || y > target->bottomY) {
        if (!rise) return -1;
        int cap = y < target->topY ? target->topY : target->bottomY;
        along = (cap-muzzle.y)*4096/rise;
        if (along < near || along > far || along < 0) return -1;
    }
    return along;
}

int combatFire(const CombatFirearm *firearm, CombatPoint actor, int yaw,
               const CombatCylinder *target, CombatObstruction blocked, uint32_t *random)
{
    int dx = (target->x-actor.x)/16, dz = (target->z-actor.z)/16;
    int distance = sqrt32(dx*dx+dz*dz)*16;
    int angle = combatDirection(dx, dz);
    int aimError = abs(((angle-yaw+2048)&4095)-2048);
    bool locked = distance < firearm->aimRange && aimError <= firearm->aimAngle &&
                  (!blocked || !blocked(actor.x, actor.z, target->x, target->z));
    if (locked) yaw = angle;

    CombatPoint muzzle = {
        actor.x+((sinLerp(yaw*8)*firearm->muzzleAhead) >> 12),
        actor.y+firearm->muzzleY,
        actor.z+((cosLerp(yaw*8)*firearm->muzzleAhead) >> 12)
    };
    int pitch = locked ? combatDirection((target->topY+target->bottomY)/2-muzzle.y,
                                          distance-firearm->muzzleAhead) : 0;

    unsigned damageQ12 = 0;
    for (int pellet = 0; pellet < firearm->pellets; pellet++) {
        int offset = (firearm->spread*randomQ12(random)) >> 12;
        int ring = pellet*firearm->ringAdvance+((firearm->ringStep*((int)randomQ12(random)-2048)) >> 12);
        int heading = yaw+((offset*sinLerp(ring*8)) >> 12);
        int elevation = pitch+((offset*cosLerp(ring*8)) >> 12);
        int sine = sinLerp(heading*8), cosine = cosLerp(heading*8);
        int along = rayContact(muzzle, target, sine, cosine, sinLerp(elevation*8));
        if (along < 0 || along > firearm->range) continue;
        int hitX = muzzle.x+((along*sine) >> 12), hitZ = muzzle.z+((along*cosine) >> 12);
        if (blocked && blocked(muzzle.x, muzzle.z, hitX, hitZ)) continue;
        // Each hit varies between 87.5 and 112.5 percent of the base damage.
        damageQ12 += firearm->pelletDamage*(18432-randomQ12(random))/4;
    }
    return damageQ12 >> 12;
}
