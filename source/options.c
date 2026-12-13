// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 Settings_RestoreDefaults and Settings_ScreenAndVolUpdate.
// Copyright (C) 2026 shdecompilations
#include "options.h"
#include "audio.h"
#include "checkpoint.h"
#include "lighting.h"
#include "particles.h"

static Settings preferences;

const Settings *optionsCurrent(void) { return &preferences; }

static void apply(void)
{
    audioMix(preferences.mono, preferences.bgm, preferences.se);
    lightingSetBrightness(preferences.brightness);
    particlesBloodColor(preferences.blood);
}

void optionsLoad(const char *dir)
{
    settingsRead(dir, &preferences);
    apply();
}
