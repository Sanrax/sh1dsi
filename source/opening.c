// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEvent_CutsceneOpening. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include "opening.h"
#include "field_audio.h"
#include "player.h"

enum { Look = 132, FirstLine = 162, LastKey = 852, LastLine = LastKey+90, End = LastLine+240 };
typedef struct { int16_t camera[7]; SceneActor hero; } Frame;
_Static_assert(sizeof(Frame) == 22, "opening DMS layout");
static Frame track[73];
static int origin[3], projection;
static CameraPose camera;

static const SceneCue cues[] = {
    {FirstLine, 312, 0}, {360, 450, 0}, {450, 570, 0},
    {570, 750, 0}, {LastLine, LastLine+180, 0}
};

static void pose(unsigned age)
{
    // OPEN.DMS runs at 10, 8, then 4 keys per second.
    static const SceneCut cuts[] = {
        {0, 0, 22, 683, 0}, {Look, 22, 26, 546, 0}, {FirstLine, 26, 72, 273, 0}
    };
    SceneKeys keys = cinematicKeys(cuts, sizeof cuts/sizeof *cuts, age);
    const Frame *a = track+keys.first, *b = track+keys.next;
    int c[6];
    for (unsigned i = 0; i < 6; i++)
        c[i] = 16*(origin[i%3] + cinematicLerp(a->camera[i], b->camera[i], keys.fraction));
    camera = (CameraPose){c[0],c[1],c[2],c[3],c[4],c[5]};
    projection = cinematicLerp(a->camera[6], b->camera[6], keys.fraction);
    SceneActor hero = cinematicActor(a->hero, b->hero, keys.fraction);
    playerScriptedPose(16*(origin[0]+hero.x), 16*(origin[2]+hero.z), hero.yaw);
}

static bool advance(unsigned age)
{
    if (age <= LastKey+1) pose(age);
    playerTick(0, 0, age < Look ? PlayerScriptedWalk : PlayerLookAround);
    return true;
}

static void finish(bool skipped)
{
    if (skipped) pose(End);
    playerResumeSceneCamera(camera, playerRoadHeading(), 4096/20, 4096);
}

static CameraPose view(void) { return camera; }
static int lens(void) { return projection; }

static const Cinematic opening = {
    .asset = "openingtext", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = End, .skipFrom = 1, .skipUntil = End-60, .reveal = 20,
    .advance = advance, .view = view, .projection = lens, .finish = finish
};

bool openingActive(void) { return cinematicPlaying(&opening); }

bool openingStart(SceneOpen open)
{
    if (cinematicActive()) return false;
    FILE *file = open("opening");
    if (!file) return false;
    char magic[4];
    bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHO1", 4) &&
              fread(origin, sizeof origin, 1, file) == 1 && fread(track, sizeof track, 1, file) == 1 &&
              playerLoadLook(file, 40, 2) && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!ok || !cinematicStart(&opening, open)) return false;
    fieldAudioLoop(OpeningAmbience, fieldAudioVolume(OpeningAmbience));
    playerStopMovement();
    pose(0);
    return true;
}
