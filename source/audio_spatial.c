// SPDX-License-Identifier: GPL-3.0-only
// Distance attenuation and stereo balance adapted from Sfx_WithFlagsPlay.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "audio_spatial.h"

enum { LevelMax = 255, BalanceMax = 127, StereoWeight = 2*BalanceMax, MixWeight = LevelMax*StereoWeight };

static CameraVector offsetQ6(CameraVector a, CameraVector b)
{
    return (CameraVector){(a.x-b.x)>>6, (a.y-b.y)>>6, (a.z-b.z)>>6};
}

static int length(CameraVector offset)
{
    int64_t square = (int64_t)offset.x*offset.x+(int64_t)offset.y*offset.y+(int64_t)offset.z*offset.z;
    return sqrt32(square > UINT32_MAX ? UINT32_MAX : (uint32_t)square);
}

static int attenuation(int x)
{
    // Math_Pow2Neg's Q12 lookup, including the original second entry.
    static const uint16_t powers[] = {
        4096, 4045, 3922, 3838, 3756, 3675, 3596, 3519, 3443, 3370, 3298,
        3227, 3158, 3090, 3024, 2959, 2896, 2834, 2773, 2714, 2655, 2598,
        2543, 2488, 2435, 2383, 2332, 2282, 2233, 2185, 2138, 2092, 2048
    };
    int whole = x>>12;
    if (whole >= 12) return 0;
    if (whole < -2) return 4*4096;
    unsigned step = (x&4095)>>7, fraction = (x&127)<<5;
    int a = powers[step], b = powers[step+1];
    if (whole >= 0) {
        a >>= whole;
        b >>= whole;
    } else {
        a <<= -whole;
        b <<= -whole;
    }
    return (a*(4096-fraction)>>12)+(b*fraction>>12);
}

SpatialMix audioSpatialMix(const CameraPose *camera, CameraVector player, CameraVector sound,
                           unsigned toneVolume, unsigned sourceLevel)
{
    CameraVector eye = {camera->x, camera->y, camera->z};
    int cameraGain = attenuation((64*length(offsetQ6(eye, player))-10240)/10);
    if (cameraGain > 4096) cameraGain = 4096;
    int soundGain = attenuation((64*length(offsetQ6(sound, player))-24576)/4);
    int gain = (cameraGain*soundGain)>>12;
    if (gain > 8192) gain = 8192;
    unsigned level = (sourceLevel*gain)>>12;
    if (level > LevelMax) level = LevelMax;
    return audioStereoMix(camera, sound, toneVolume, level);
}

SpatialMix audioStereoMix(const CameraPose *camera, CameraVector sound, unsigned toneVolume, unsigned level)
{
    CameraVector eye = {camera->x, camera->y, camera->z};
    if (!level) return (SpatialMix){0,64};

    CameraVector offset = offsetQ6(sound, eye);
    CameraVector ahead = offsetQ6((CameraVector){camera->watchX, camera->y, camera->watchZ}, eye);
    int64_t denominator = (int64_t)length(ahead)*length(offset);
    int64_t cross = (int64_t)ahead.z*offset.x-(int64_t)ahead.x*offset.z;
    int balance = denominator ? BalanceMax*cross/denominator : 0;
    if (balance < -BalanceMax) balance = -BalanceMax;
    if (balance > BalanceMax) balance = BalanceMax;
    // The PS1 cuts the opposite side. Preserve its relative levels in
    // a DSi channel's pan and normalize the summed gain at the centre.
    unsigned total = StereoWeight-abs(balance);
    unsigned right = balance < 0 ? BalanceMax+balance : BalanceMax;
    return (SpatialMix){(toneVolume*level*total+MixWeight/2)/MixWeight, (BalanceMax*right+total/2)/total};
}
