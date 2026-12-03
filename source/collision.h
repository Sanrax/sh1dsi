#ifndef SH1_COLLISION_H
#define SH1_COLLISION_H
#include "room.h"
#include <stdio.h>

typedef enum { NoFloorData, LegacyWalkways, LegacyCourtyardFloors, CountedFloorPlanes,
               CountedGroundPlanes } FloorLayout;
typedef enum { LegacyEdges, ExpandedEdges, CountedEdges, HeightEdges, HeightEdgesAndCylinders } EdgeLayout;
bool collisionLoad(RoomInput *input, SchoolRoom room, EdgeLayout edgeLayout, FloorLayout floorLayout,
                   RoomOrigin origin);
typedef struct { int height, slopeX, slopeZ; } Floor;
Floor collisionFloor(int x, int z);
void collisionMove(int *worldX, int *worldZ, int dx, int dz, int floorHeight);
void collisionMoveActor(int *worldX, int *worldZ, int dx, int dz, int floorHeight, int radius);
bool collisionBlocksLine(int fromX, int fromZ, int toX, int toZ);

#endif
