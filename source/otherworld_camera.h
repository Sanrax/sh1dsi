#ifndef SH1_OTHERWORLD_CAMERA_H
#define SH1_OTHERWORLD_CAMERA_H

#include "camera.h"

typedef struct {
    CameraMotion motion;
    bool finalShot;
} OtherworldCamera;

void otherworldCameraStart(OtherworldCamera *camera);
void otherworldCameraAdvance(OtherworldCamera *camera, int dt);

#endif
