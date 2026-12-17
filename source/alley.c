// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEven_CutsceneAlleyGetsDarker and func_800DCF38.
// Copyright (C) 2026 shdecompilations.
#include <string.h>
#include "alley.h"
#include "audio.h"
#include "field_audio.h"
#include "map_trigger.h"
#include "player.h"

enum { FirstPoint = 23, LastPoint = 70, Blackout = 134, Strike = Blackout+86, Lit = Strike+30 };
static MapPoint points[LastPoint-FirstPoint+1];
static int ambience, darkness;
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
        bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHAL", 4) &&
                  playerLoadGesture(file, 21, 150, 10) &&
                  fread(points, sizeof points, 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
        fclose(file);
        if (!ok) return false;
        audioSetVolume(ambience, fieldAudioVolume(AlleyAmbience)*3/4);
        darkness = 60*4096;
        lit = false;
    }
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

static bool insideBox(const GameState *state, unsigned i)
{
    const MapPoint *p = &points[i-FirstPoint];
    return mapTriggerContains(state, p->x, p->z, MapTriggerBox, p->a, p->b);
}

const Cinematic *alleyTrigger(GameState *state, bool action)
{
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
    if (!gameEvent(state, 19)) {
        if (insideBox(state, 27)) return &deadEnd;
    } else if (action) {
        const MapPoint *edge = &points[70-FirstPoint];
        if (insideBox(state, 69) || playerFacingMapEdge(edge->x, edge->z, edge->a/64, edge->b))
            return &deadEnd;
    }
    return NULL;
}
