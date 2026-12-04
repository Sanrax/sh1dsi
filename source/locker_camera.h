#ifndef SH1_LOCKER_CAMERA_H
#define SH1_LOCKER_CAMERA_H
#include "camera.h"

typedef enum { LockerCameraIdle, LockerCameraFollowing, LockerCameraFixed } LockerCameraState;

CameraOverride lockerCameraOverride(LockerCameraState *state, int x, int z, unsigned flags);

#endif
