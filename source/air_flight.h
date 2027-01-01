// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_AIR_FLIGHT_H
#define SH1_AIR_FLIGHT_H
#include "air_behavior.h"
#include "collision_ceiling.h"

// sharedData_800E21D0.field_B4, in forward, vertical, pitch, yaw, roll, neck order.
typedef struct {
    int brake, acceleration, target, remaining;
} AirAxis;

typedef struct {
    AirAxis axis[6];
    int32_t flags;
} AirFlight;

void airFly(AirScreamer *a, AirFlight *flight, const AirTracks *tracks,
            const CollisionCeilings *ceilings, int dt);
#endif
