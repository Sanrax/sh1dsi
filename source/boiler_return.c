// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S06 event 4. Original event copyright (C) 2026 shdecompilations.
#include <nds.h>
#include "boiler_return.h"
#include "game_state.h"
#include "lighting.h"

enum { Reveal = 121, StartAmbience = 346, SecondShot = 612, FlashlightOn = 675, ReturnEnd = 1485 };
static const CameraPose views[] = {
    {92037, -14049, -53002, 88432, -6225, -66928},
    {90562, -21217, -83763, 86999, -9830, -72540}
};
static const Cinematic boiler;

int boilerReturnBellAttenuation(void)
{
    unsigned age = cinematicAge();
    if (!cinematicPlaying(&boiler)) return 614;
    if (age < StartAmbience) return 4096;
    if (age < StartAmbience+90) return 614*(age-StartAmbience)/90;
    return 614;
}

bool boilerReturnStart(SceneOpen open)
{
    if (!cinematicStart(&boiler, open)) return false;
    playerScriptedPose(88268, -59881, 2048);
    lightingOverride((EnvironmentPair){PresetBoilerReturn, 4});
    lightingExtinguishFlashlight();
    return true;
}

static CameraPose view(void) { return views[cinematicAge() >= SecondShot]; }
static void release(void) { lightingOverride((EnvironmentPair){0}); }

static void finish(bool skipped)
{
    // MAP1_S06 func_800D5614 sets 143 even when skipping the first line.
    if (skipped) gameSetEvent(&activeGame, SchoolBellStarted, true);
    gameSetEvent(&activeGame, BoilerReturnSeen, true);
    playerScriptedPose(87859, -62504, 2048);
    // MAP1_S06 keeps the second shot and the pre-event road state.
    playerContinueSceneCamera(views[1], -136, 4*4096, 4096/20);
    lightingEnableFlashlight();
}

static bool advance(unsigned age)
{
    if (age == StartAmbience) gameSetEvent(&activeGame, SchoolBellStarted, true);
    if (age == SecondShot) playerScriptedPose(87859, -62504, 2048);
    if (age == FlashlightOn) lightingEnableFlashlight();
    return playerTick(0, 0, PlayerMove) || age == SecondShot;
}

static const SceneCue cues[] = {
    {251, 344, 173}, {437, 610, 465}, {738, 954, 0}, {954, 1140, 0}, {1140, 1356, 0}
};
static const Cinematic boiler = {
    .border = BorderForce,
    .asset = "boilerreturn", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = ReturnEnd, .skipFrom = Reveal, .skipUntil = ReturnEnd, .reveal = Reveal,
    .advance = advance, .view = view, .finish = finish, .release = release
};
