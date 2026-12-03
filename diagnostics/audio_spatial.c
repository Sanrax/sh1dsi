// Exercise distance gain and stereo orientation with fixed scene coordinates.
#include "audio_spatial.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

unsigned sqrt32(unsigned value) { return (unsigned)sqrt((double)value); }

int main(void)
{
    enum { Metre = 4096 };
    const CameraPose north = {.watchZ = 4096};
    const CameraVector player = {0};
    SpatialMix center = audioSpatialMix(&north, player, player, 55, 128);
    assert(center.volume == 55 && center.pan == 64);
    SpatialMix distant = audioSpatialMix(&north, player, (CameraVector){0,0,10*Metre}, 55, 128);
    assert(distant.volume == 14 && distant.pan == 64);
    SpatialMix left = audioSpatialMix(&north, player, (CameraVector){-6*Metre,0,0}, 55, 128);
    SpatialMix right = audioSpatialMix(&north, player, (CameraVector){6*Metre,0,0}, 55, 128);
    assert(left.volume == 14 && right.volume == left.volume && left.pan == 0 && right.pan == 127);
    const CameraPose south = {.watchZ = -4096};
    SpatialMix reverse = audioSpatialMix(&south, player, (CameraVector){6*Metre,0,0}, 55, 128);
    assert(reverse.volume == right.volume && reverse.pan == left.pan);
    const CameraPose far = {.z = -51200, .watchZ = 4096};
    SpatialMix overShoulder = audioSpatialMix(&far, player, (CameraVector){0,0,6*Metre}, 55, 128);
    assert(overShoulder.volume == 14 && overShoulder.pan == 64);
    SpatialMix inaudible = audioSpatialMix(&far, player, (CameraVector){0,0,100*Metre}, 55, 128);
    assert(!inaudible.volume && inaudible.pan == 64);
    puts("Verified listener attenuation, camera distance, panning and the silent cutoff.");
}
