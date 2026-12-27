#ifndef SH1_PLAYER_PATH_H
#define SH1_PLAYER_PATH_H

#include "player.h"

typedef struct { int x, z; } PlayerWaypoint;
typedef struct {
    const PlayerWaypoint *points;
    unsigned count, index, step;
    int finalAngle, bearing, distance;
    PlayerAction move, action;
    int rawDelta;
    bool slow;
} PlayerPath;

int playerVectorLength(int dx, int dz);

// The caller owns the waypoints until count returns to zero. Zero points
// applies the same braking state as Player_ControlFreeze.
void playerPathStart(PlayerPath *path, const PlayerWaypoint *points, unsigned count,
                     int finalAngle, PlayerAction move);
void playerPathAdvance(PlayerPath *path, int x, int z, int *yaw, int dt);
void playerPathControl(PlayerPath *path, int x, int z, int *yaw, int *speed, int frame, int dt);
bool playerPathTick(PlayerPath *path);

#endif
