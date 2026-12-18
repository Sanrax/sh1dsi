// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEven_CutsceneAlleyGetsDarker and func_800DCF38.
// Copyright (C) 2026 shdecompilations.
#include <string.h>
#include "alley.h"
#include "audio.h"
#include "audio_spatial.h"
#include "field_audio.h"
#include "opening.h"
#include "player.h"

enum { Blackout = 134, Strike = Blackout+86, Lit = Strike+30 };
static int ambience, darkness, wheel;
static bool lit;

static void shade(void)
{
    if (lit) lightingTransition((EnvironmentPair){PresetAlleyDark, PresetLighter}, 4096);
    else lightingTransition((EnvironmentPair){1, PresetAlleyDark}, darkness/100);
}

bool alleyEnter(RoomId room, RoomId from, SceneOpen open)
{
    if (room == AlleyEntrance) {
        ambience = fieldAudioLoop(AlleyAmbience, fieldAudioVolume(AlleyAmbience)*7/8);
        return true;
    }
    if (from == AlleyEntrance) {
        FILE *file = open("alley");
        if (!file) return false;
        char magic[4];
        bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHA2", 4) &&
                  playerLoadGesture(file, 21, 150, 10) &&
                  fgetc(file) == EOF && !ferror(file);
        fclose(file);
        if (!ok) return false;
        openingStopAmbience();
        audioSetVolume(ambience, fieldAudioVolume(AlleyAmbience)*3/4);
        darkness = 60*4096;
        lit = false;
    }
    audioStop(wheel);
    wheel = 0;
    shade();
    return true;
}

static bool advance(unsigned age)
{
    if (age <= Blackout) {
        darkness = 80*4096 + age*9*4096/60;
        shade();
    } else if (age >= Strike && age <= Lit) {
        if (age == Strike) {
            fieldAudioPlayMixed(MatchStrike, fieldAudioVolume(MatchStrike)/2, 64);
            playerHoldMatch(true);
        }
        lightingTransition((EnvironmentPair){PresetAlleyDark, PresetLighter}, (age-Strike)*4096/30);
    }
    playerTick(0, 0, age >= Blackout ? PlayerGesture : PlayerMove);
    return true;
}

static void finish(bool skipped)
{
    (void)skipped;
    playerStopMovement();
}

static bool idle(unsigned age)
{
    (void)age;
    return playerTick(0, 0, PlayerMove);
}

static const SceneCue lines[] = {{1,121,0}, {Lit,Lit+120,0}};
static const Cinematic match = {
    .asset = "matchtext", .cues = lines, .count = 2, .duration = Lit+120,
    .advance = advance, .finish = finish
};
static const Cinematic deadEnd = {
    .asset = "deadend", .cues = lines, .count = 1, .duration = 121,
    .advance = idle, .finish = finish
};

unsigned alleySceneFlag(GameState *state)
{
    if (cinematicPlaying(&deadEnd)) return 19;
    if (!cinematicPlaying(&match)) return 0;
    unsigned next = cinematicAge()+1;
    if (next == Blackout) gameSetEvent(state, 16, true);
    if (next == Lit) {
        lit = true;
        gameSetEvent(state, 17, true);
    }
    return 0; // Set during playback, before the last caption.
}

static void wheelSound(const GameState *state)
{
    // MAP0_S00 Sfx_WithFalloffAndPitchPlay, 1358 at a quarter level.
    const CameraVector source = {-1099038,-1802,1006469};
    int dx = (state->x-source.x)>>4, dz = (state->z-source.z)>>4;
    if (gameEvent(state, 24) || state->room != NightmareAlley ||
        (int64_t)dx*dx+(int64_t)dz*dz >= (8*256)*(8*256)) {
        if (wheel) audioStop(wheel);
        wheel = 0;
        return;
    }
    SpatialMix mix = audioSpatialMix(playerView(), (CameraVector){state->x,0,state->z},
                                    source, fieldAudioVolume(WheelCreak), 64);
    if (!audioOwnsChannel(wheel)) wheel = fieldAudioLoop(WheelCreak, mix.volume);
    if (wheel > 0) {
        audioSetVolume(wheel, mix.volume);
        audioSetPan(wheel, mix.pan);
    }
}

const Cinematic *alleyTrigger(GameState *state)
{
    wheelSound(state);
    if (!gameEvent(state, 15) && state->x < -200*4096) {
        // D_800DFB28 projects one metre south from the gate. Turning
        // back cannot undo the fade or restore the previous street.
        int distance = 256*4096-state->z;
        if (distance > 4096) distance = 4096;
        int level = 60*4096 + distance*20;
        if (level > darkness) {
            darkness = level;
            shade();
        }
        if (distance == 4096) {
            gameSetEvent(state, 15, true);
            return &match;
        }
    }
    if (!gameEvent(state, 19) && openingInsideBox(state, 27)) return &deadEnd;
    // Map_RoomBgmInit uses these four flags for separate score layers.
    for (unsigned i = 0; i < 4; i++)
        if (!gameEvent(state, 20+i) && openingInsideBox(state, 32+i))
            gameSetEvent(state, 20+i, true);
    return NULL;
}
