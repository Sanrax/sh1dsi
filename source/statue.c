// SPDX-License-Identifier: GPL-3.0-only
// Adapted from MAP1_S01 event 6 and the original smoke parameters.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "audio.h"
#include "statue.h"
#include "player.h"
#include "particles.h"
#include "pickup.h"

enum { WarpAge = 67, SmokeAge = 219, FadeAge = 581, FadeLength = 29 };

static struct {
    uint32_t bytes;
    uint16_t loop, rate;
    uint8_t volume, pan;
    uint16_t reserved;
} audio;
_Static_assert(sizeof audio == 12, "statue sound layout");
static uint8_t *samples;
static unsigned smokeTexture, smokePalette;
static int channel = -1;

static unsigned age, fadeStart;
static bool closeCamera, fumes, opened;
static int previousCameraHeading;
static const CameraPose pourView = {-244162, -1679, 399278, -240025, -9379, 413163};

bool statueLoad(FILE *file, unsigned textureOffset, unsigned palette)
{
    if (fread(&audio, sizeof audio, 1, file) != 1 || !audio.bytes ||
        audio.bytes > 80*1024 || !audio.rate || (audio.bytes & 3) ||
        (audio.loop & 1) || 2u*audio.loop >= audio.bytes || audio.volume > 127 || audio.pan > 127 ||
        audio.reserved)
        return false;
    statueUnload();
    samples = malloc(audio.bytes);
    if (!samples) return false;
    // Keep the sample in the room stream's read-ahead window.
    for (unsigned offset = 0; offset < audio.bytes;) {
        unsigned bytes = audio.bytes-offset;
        if (bytes > 2048) bytes = 2048;
        if (fread(samples + offset, 1, bytes, file) != bytes) {
            statueUnload();
            return false;
        }
        offset += bytes;
    }
    DC_FlushRange(samples, audio.bytes);
    smokeTexture = textureOffset >> 3;
    smokePalette = palette*2;
    return true;
}

bool statueActive(void) { return age != 0; }

static void statueCancel(void)
{
    if (channel >= 0) audioStop(channel);
    channel = -1;
    age = 0;
    closeCamera = fumes = false;
}

void statueUnload(void)
{
    statueCancel();
    audioFree(samples);
    samples = NULL;
}

bool statueCamera(void) { return closeCamera; }
bool statueView(CameraPose *view)
{
    if (!closeCamera) return false;
    *view = pourView;
    return true;
}

bool statueOpened(void) { return opened; }
unsigned statueFlags(void) { return opened ? HandOpened : 0; }
void statueRestore(unsigned flags) { opened = (flags & HandOpened) != 0; }

bool statueStart(void)
{
    if (!samples || age || opened || !inventoryAmount(ItemChemical)) return false;
    age = 1;
    fadeStart = 0;
    fumes = false;
    return true;
}

static void startSmoke(void)
{
    particlesStartSmoke();
    // The repeat point is in words. The length register covers the loop only.
    channel = audioPlayOwned(samples, samples, audio.bytes-2u*audio.loop, audio.rate,
                              audio.volume, audio.pan, true, audio.loop/2);
}

bool statueTick(unsigned pressed)
{
    if (!age) return false;
    ++age;
    if (!fadeStart && (age == FadeAge || (pressed & KEY_START))) {
        fadeStart = age;
        if (channel >= 0) audioStop(channel);
        channel = -1;
    }
    if (fadeStart) {
        unsigned fade = age-fadeStart;
        if (fade >= FadeLength) {
            setBrightness(1, -16);
            opened = true;
            if (closeCamera)
                playerResumeSceneCamera(pourView, previousCameraHeading, 4096/20, 0);
            closeCamera = false;
            age = 0;
            return true;
        }
        setBrightness(1, -(int)(16*fade/FadeLength));
    } else if (age == WarpAge) {
        previousCameraHeading = playerRoadHeading();
        playerWarpForPour();
        closeCamera = true;
    } else if (age == SmokeAge) {
        startSmoke();
        fumes = true;
    }
    return false;
}

unsigned statueBorder(void)
{
    if (closeCamera) return 19;
    unsigned slide = fadeStart ? fadeStart : age;
    return 6+13*slide/WarpAge;
}

void statueDrawSmoke(void)
{
    if (!fumes || age < SmokeAge || age >= FadeAge) return;
    particlesDrawSmoke(age-SmokeAge, smokeTexture, smokePalette);
}
