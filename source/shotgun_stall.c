// SPDX-License-Identifier: GPL-3.0-only
// Adapted from MAP1_S02 event 15.
// Copyright (C) 2026 shdecompilations
#include "cinematic.h"
#include <nds.h>
#include "game_state.h"
#include "audio.h"
#include <stdlib.h>
#include <string.h>
#include "shotgun_stall.h"

enum { StallFullyOpen = -1280, StallCameraAge = 8, StallEndAge = 523 };
static int stallAge = -1, stallAngle;
static uint8_t *stallAudio;

bool shotgunStallStart(const char *dir)
{
    char path[64];
    snprintf(path, sizeof path, "%s/shotgunstall.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    struct { char magic[4]; uint32_t bytes; } header;
    bool valid = fread(&header, sizeof header, 1, file) == 1 && !memcmp(header.magic, "SHRS", 4) &&
                 header.bytes == 144*18*8*28;
    uint8_t *audio = valid ? malloc(2*header.bytes) : NULL;
    valid = audio && fread(audio, header.bytes, 2, file) == 2 && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!valid) {
        free(audio);
        return false;
    }
    stallAudio = audio;
    DC_FlushRange(audio, header.bytes*2);
    audioPlayPriority(AudioDialogue, audio, audio, header.bytes, 37800, 84, 0, false, 0);
    audioPlayPriority(AudioDialogue, audio, audio+header.bytes, header.bytes, 37800, 84, 127, false, 0);
    stallAge = stallAngle = 0;
    return true;
}

bool shotgunStallOpened(void) { return activeGame.schoolFlags & ShotgunStallOpen; }
bool shotgunStallActive(void) { return stallAge >= 0; }
int shotgunStallAngle(void) { return shotgunStallOpened() ? StallFullyOpen : stallAngle; }

void shotgunStallCancel(void)
{
    audioFree(stallAudio);
    stallAudio = NULL;
    stallAge = -1;
    stallAngle = 0;
}

static CameraPose stallCamera(void)
{
    int time = stallAge-StallCameraAge-60;
    if (time < 0) time = 0;
    if (time > 300) time = 300;
    int pan = -6144*time/300;
    return (CameraPose){86016+pan, -2048, 245760, 69632+pan, -2048+pan, 245760};
}

bool shotgunStallView(CameraPose *view)
{
    if (stallAge < StallCameraAge) return false;
    *view = stallCamera();
    return true;
}

bool shotgunStallTick(void)
{
    unsigned age = ++stallAge;
    if (age >= StallEndAge) {
        cinematicBorderEnd();
        playerResumeSceneCamera(stallCamera(), playerRoadHeading(), 4096/30, 4096);
        shotgunStallCancel();
        activeGame.schoolFlags |= ShotgunStallOpen;
        return true;
    }
    if (age == StallCameraAge) cinematicBorderStart(BorderFade);
    if (age < StallCameraAge) return playerTick(0, 0, PlayerMove);
    unsigned motion = age-StallCameraAge;
    if (motion & 1) return false;
    int rate = 0;
    if (motion >= 18 && motion < 30) rate = -512;
    else if (motion >= 30 && motion < 60) rate = 56;
    else if (motion >= 60 && motion <= 420) rate = 56*(int)(motion-60)/60-398;
    else if (motion > 420) rate = -62;
    stallAngle += (rate*136) >> 12;
    if (stallAngle < StallFullyOpen) stallAngle = StallFullyOpen;
    return true;
}
