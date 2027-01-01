// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_AIR_CONTROL_H
#define SH1_AIR_CONTROL_H
#include "air_flight.h"

typedef struct {
    AirScreamer *actor;
    AirFlight *flight;
    const AirTracks *tracks;
    const AirTarget *player;
    const CollisionCeilings *ceilings;
    AirPerception senses;
    unsigned self, count;
    const CombatCylinder *bodies;
    bool persist, splash, blood, summon;
} AirControl;

typedef enum {
    StandStill, StandWatch, StandTurn, StandAdvance, StandPivot, StandBack,
    StandStrike, StandDrop, HoverAdvance, HoverFace, HoverBack, HoverTurn,
    HoverStrike, HoverDrop, HoverDive, GlideAdvance, GlideStrike, GlideDrop, GlideTurn
} AirDrive;

void airControl(AirControl *c);
void airSteer(AirControl *c, AirDrive drive, unsigned first, unsigned second);
#endif
