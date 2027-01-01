// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_AIR_NAVIGATION_H
#define SH1_AIR_NAVIGATION_H
#include "air_control.h"

bool airFloored(const AirScreamer *a);
bool airCanGlide(const AirControl *c);
bool airCanRise(const AirControl *c);
bool airCanLand(const AirScreamer *a);
bool airLanded(const AirControl *c);
int airGlideExit(const AirControl *c);
int airWalkExit(const AirControl *c);
bool airFarFromHome(const AirScreamer *a);
int airRetreatChance(const AirControl *c, int distance);
int airAttackChance(const AirControl *c, int distance);
int airHeightLimit(const AirTarget *player);
bool airClearPath(const AirControl *c, CombatPoint target, CombatPoint *reached);
void airNavigate(AirControl *c);
void airPlace(AirControl *c, int step);
void airAhead(AirControl *c, bool flying, int distance, int angle);
void airAround(AirControl *c, bool flying, CombatPoint center, int radius);
void airPatrol(AirControl *c, int posture);
void airFollow(AirControl *c, bool flying);
void airApproach(AirControl *c, bool flying);
int airIntercept(AirControl *c);
bool airEvade(AirControl *c);
#endif
