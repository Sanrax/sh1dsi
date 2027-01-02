#ifndef SH1_COLLISION_H
#define SH1_COLLISION_H
#include "combat.h"
#include "room.h"
#include <stdio.h>

typedef enum { NoFloorData, CountedFloorPlanes, CountedGroundPlanes } FloorLayout;
typedef enum { CountedEdges, HeightEdges, HeightEdgesAndCylinders } EdgeLayout;
bool collisionLoad(RoomInput *input, RoomId room, EdgeLayout edgeLayout, FloorLayout floorLayout,
                   RoomOrigin origin);
typedef struct { int height, slopeX, slopeZ, type; } Floor;
Floor collisionFloor(int x, int z);
void collisionMove(int *worldX, int *worldZ, int dx, int dz, int floorHeight);
void collisionMoveFlying(int *worldX, int *worldZ, int dx, int dz, int bottom, int radius);
void collisionMoveActor(int *worldX, int *worldZ, int dx, int dz, int floorHeight, int radius);
typedef enum { RunClear, RunLowObstacle, RunHighObstacle } RunObstacle;
RunObstacle collisionRunObstacle(CombatPoint feet, int sine, int cosine, int speed, bool *close);
// actor indexes the supplied bodies. Misses and scenery return -1.
typedef struct { CombatPoint point; int distance, height; bool hit; int8_t actor; } CollisionRay;
CollisionRay collisionTrace(CombatPoint from, CombatPoint to, const CombatCylinder *bodies, unsigned count);
bool collisionWallHit(CombatPoint from, CombatPoint to, CombatPoint *hit);
bool collisionBlocksLine(CombatPoint from, CombatPoint to);

#endif
