// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_AIR_POSE_H
#define SH1_AIR_POSE_H
#include "air_behavior.h"
#include "actor_asset.h"
#include "actor_collision.h"

typedef struct {
    ActorMatrix bones[17];
    CombatPoint origin;
    ActorCollision shape;
    int aimY;
} AirPose;

void airBuildPose(AirPose *pose, AirScreamer *a, const ActorAsset *asset,
                  const AirTracks *tracks, bool centered);
CombatAim airStrikeAim(const AirPose *pose, const AirTracks *tracks, bool scratch);
#endif
