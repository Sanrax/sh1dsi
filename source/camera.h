#ifndef SH1_CAMERA_H
#define SH1_CAMERA_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct CameraPose {
    int x, y, z, watchX, watchY, watchZ;
} CameraPose;

typedef struct { int16_t minX, maxX, minZ, maxZ; } CameraArea;
typedef struct {
    CameraArea switching, movement;
    uint8_t flags, type;
    int8_t maxY, minY, watchY;
    uint8_t mode, pitch, yaw;
} CameraRoad;

enum { CameraMaxRoads = 99, CameraNoRoad = -1, CameraNormalSchoolUpper = 4 };
typedef struct { unsigned count; CameraRoad roads[CameraMaxRoads]; } CameraRoads;

bool cameraLoadRoads(FILE *file, unsigned map, CameraRoads *out);
int cameraSelectRoad(const CameraRoads *map, int old, int x, int z, int heading, bool nearEnemy);
bool cameraPointChase(const CameraRoad *road, int x, int z, int bottomY, int topY,
                      int headingSin, int headingCos, CameraPose *out);

#endif
