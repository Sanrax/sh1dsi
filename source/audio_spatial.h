#ifndef SH1_AUDIO_SPATIAL_H
#define SH1_AUDIO_SPATIAL_H

#include "camera.h"

typedef struct { uint8_t volume, pan; } SpatialMix;
SpatialMix audioStereoMix(const CameraPose *camera, CameraVector sound, unsigned toneVolume, unsigned level);
SpatialMix audioSpatialMix(const CameraPose *camera, CameraVector player, CameraVector sound,
                           unsigned toneVolume, unsigned sourceLevel);

#endif
