// SPDX-License-Identifier: GPL-3.0-only
// USA MAP2_S00 MapEvent_DoorOfEclipseEnter, callback 18.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include "town_note.h"
#include "game_state.h"
#include "lighting.h"
#include "player.h"

static unsigned line, lightAt;

static bool complete(void)
{
    // Keep the automatic road camera and Harry's idle animation moving.
    playerTick(0, 0, PlayerMove);
    unsigned age = cinematicAge();
    if (age <= 360) {
        // D_800F1A24 is a percentage in Q12. The cosine overshoots
        // 100 percent halfway through. WorldEnv clamps the blend there.
        int angle = age*4096/(60*12);
        int percent = 40*4096 + 60*(4096-cosLerp(angle*8));
        lightingTransition((EnvironmentPair){1, PresetAlleyDark}, percent/100);
        if (age == 91) cinematicPrompt(0);
        if (age == 270) cinematicDismissPrompt();
    } else if (age == 361) {
        lightingTransition((EnvironmentPair){1, PresetAlleyDark}, 4096);
        lightingExtinguishFlashlight();
    } else if (age > 374) {
        // USA step 3 starts at MAP_MSG 36 and continues to 37.
        if (line < 3) {
            if (cinematicPrompt(line)) line++;
        } else if (!lightAt) {
            lightingOverride((EnvironmentPair){PresetAlleyDark, 3});
            lightingEnableFlashlight();
            lightAt = age;
        } else if (age-lightAt >= 72) {
            gameSetEvent(&activeGame, EclipseSeen, true);
            return true;
        }
    }
    return false;
}

bool townEclipseStart(SceneOpen open)
{
    static const Cinematic scene = {
        .asset = "eclipse", .count = 3, .complete = complete,
        // SysFlag_CutsceneActive suppresses the border projection change
        // in Screen_CutsceneCameraStateUpdate, even on an automatic road.
        .border = BorderTrackForce, .reveal = 45, .buttons = KEY_A | KEY_B
    };
    if (!cinematicStart(&scene, open)) return false;
    line = 1;
    lightAt = 0;
    // The first crossing replaces the normal door offset after the
    // arrival camera has been initialized. Q12(147.7, 376.5), yaw -1/4.
    playerScriptedPose(604979, 1542144, 3072);
    lightingOverride((EnvironmentPair){1,1});
    return true;
}
