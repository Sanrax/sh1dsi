#ifndef SH1_FIELD_CAMERA_H
#define SH1_FIELD_CAMERA_H

#include "camera.h"
#include "room.h"

// Final 3D view in room-local DS coordinates. Projection is the PS1
// screen distance. The renderer opens it vertically to the DSi viewport.
typedef struct {
    CameraPose pose;
    CameraVector up;
    int projection, nearPlane;
} FieldCamera;

FieldCamera fieldCameraResolve(const Medallion *medal, RoomOrigin origin);

#endif
