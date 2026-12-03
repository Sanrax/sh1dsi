#ifndef SH1_ACTOR_COLLISION_H
#define SH1_ACTOR_COLLISION_H

#include "combat.h"

// Original s_CharaKeyframe. Coordinates and extents are signed Q12.
typedef struct {
    int16_t topY, bodyBottomY, hitBottomY, aimY;
    int16_t bodyRadius, hitRadius;
    int16_t hitX, hitZ, bodyX, bodyZ;
} ActorCollisionKey;

typedef struct { CombatCylinder body, hit; } ActorCollision;

_Static_assert(sizeof(ActorCollisionKey) == 20, "actor collision key layout");

ActorCollisionKey actorCollisionBlend(const ActorCollisionKey *first, const ActorCollisionKey *next,
                                      unsigned fraction);
ActorCollision actorCollisionWorld(const ActorCollisionKey *shape, CombatPoint origin, int yaw);

#endif
