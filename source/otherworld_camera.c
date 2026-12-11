// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S02's courtyard camera targets. Copyright (C) 2026 shdecompilations.
#include <stdlib.h>
#include "otherworld_camera.h"

void otherworldCameraStart(OtherworldCamera *camera)
{
    const CameraOverride opening = {
        .target = {-81756, -5734, -251699, -70205, -6103, -263249},
        .warpEye = true, .warpWatch = true
    };
    *camera = (OtherworldCamera){0};
    cameraTickScenePose(&camera->motion, &(CameraSubject){0}, &opening, 0, 0);
}

void otherworldCameraAdvance(OtherworldCamera *camera, int dt)
{
    // MAP1_S02 states 7–10 advance to the final target when the eye
    // enters the first target's 0.3 m bounds on both horizontal axes.
    static const CameraOverride shots[] = {
        {.target = {-86835, -9338, -242606, -53657, -4915, -279756}},
        {.target = {-72867, -20602, -221552, -80158, 0, -250716}}
    };
    CameraVector eye = camera->motion.eye;
    if (!camera->finalShot && abs(eye.x-shots[0].target.x) < 1228 &&
        abs(eye.z-shots[0].target.z) < 1228)
        camera->finalShot = true;
    cameraTickScenePose(&camera->motion, &(CameraSubject){0}, &shots[camera->finalShot], 3, dt);
}
