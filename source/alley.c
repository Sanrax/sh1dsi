// SPDX-License-Identifier: GPL-3.0-only
// MAP0_S00 MapEven_CutsceneAlleyGetsDarker and func_800DCF38.
// Copyright (C) 2026 shdecompilations.
#include <string.h>
#include "alley.h"
#include "audio.h"
#include "audio_spatial.h"
#include "field_audio.h"
#include "opening.h"
#include "particles.h"
#include "player.h"
#include "player_path.h"

static PlayerPath path;
static int stopTime, lightTime;
static enum { FirstLine, WaitForDark, Strike, Light, LastLine, Done } matchStep;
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
        bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHA4", 4) &&
                  playerLoadGesture(file, 21, 150, 10) &&
                  // MAP0_S00 uses slot zero for Cheryl or the Grey Children.
                  particlesLoadWeather(file, 2) &&
                  fgetc(file) == EOF && !ferror(file);
        fclose(file);
        if (!ok) return false;
        // func_800DCC54 requests weather 6 on the flag 14 -> 18 edge.
        particlesStartRain();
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

// func_800DCF38 continues during the first message. Flag 16 stops
// the transition even when the player leaves the message on screen.
static bool darken(void)
{
    if (!playerPathTick(&path)) return false;
    if (darkness < 100*4096) {
        darkness += path.rawDelta*9;
        shade();
    }
    return true;
}

static bool waitForStop(void)
{
    stopTime += path.rawDelta;
    return playerStopped() || stopTime > 4096;
}

static bool prepareMatch(void)
{
    return cinematicPrepareStep(darken()) && cinematicBorderShade() == 4095 && waitForStop();
}

static bool advance(unsigned age)
{
    (void)age;
    bool updated = darken();
    switch (matchStep) {
    case FirstLine:
        if (cinematicPrompt(0)) matchStep = WaitForDark;
        break;
    case WaitForDark:
        if (updated && darkness >= 100*4096) {
            path.action = PlayerGesture;
            matchStep = Strike;
        }
        break;
    case Strike:
        // PlayerState_Unk84 waits for Anim_PlayOnce to reach frame 993.
        if (updated && playerActionDone(PlayerGesture)) {
            fieldAudioPlayMixed(MatchStrike, fieldAudioVolume(MatchStrike)/2, 64);
            playerHoldMatch(true);
            lightTime = 0;
            matchStep = Light;
        }
        break;
    case Light:
        if (updated) {
            lightTime += path.rawDelta;
            lightingTransition((EnvironmentPair){PresetAlleyDark, PresetLighter}, 2*lightTime);
            if (lightTime > 2048) {
                lit = true;
                matchStep = LastLine;
            }
        }
        break;
    case LastLine:
        if (cinematicPrompt(1)) matchStep = Done;
        break;
    case Done:
        break;
    }
    return true;
}

static bool matchDone(void) { return matchStep == Done; }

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

static bool prepareDeadEnd(void) { return cinematicPrepareStep(playerPathTick(&path)) && waitForStop(); }

static const Cinematic match = {
    .border = BorderFade,
    .asset = "matchtext", .count = 2, .prepare = prepareMatch, .complete = matchDone,
    .advance = advance, .finish = finish
};
static const Cinematic deadEnd = {
    .asset = "deadend", .count = 1, .prepare = prepareDeadEnd, .complete = cinematicReadLine,
    .advance = idle, .finish = finish, .inspection = true
};

// MAP0_S00 MapEvent_CutsceneAlleyNightmare, states 1–3. The second
// Event_PathWaypointSet supplies the heading for the entire path.
static const PlayerWaypoint approach[] = {{-252*4096,219*4096}, {-251*4096,437*2048}};
static CameraMotion motion;
static CameraPose camera;

static void setCamera(CameraPose target, bool cut, int maxYawSpeed)
{
    CameraOverride shot = {.target=target, .warpEye=cut, .warpWatch=cut, .maxYawSpeed=maxYawSpeed};
    cameraTickScenePose(&motion, &(CameraSubject){0}, &shot, 0, path.rawDelta);
    camera = cameraAimView(motion.eye, &motion.aim);
    playerSetMapCamera(&camera, 224);
}

static bool approachBody(void)
{
    if (motion.active && !path.count) return true;
    if (!cinematicPrepareStep(playerPathTick(&path))) return false;
    if (!path.count && !motion.active) {
        if (cinematicBorderShade() < 4095) return false;
        if (waitForStop())
            playerPathStart(&path, approach, 2, 1280, PlayerScriptedWalk);
    } else {
        GameState hero;
        playerSavePose(&hero);
        // vcUserWatchTarget retains the first warp across the second
        // command, which limits yaw to Q12(0.039) revolutions per second.
        setCamera((CameraPose){-1042964,-3153,899317,hero.x,-2457,hero.z}, !motion.active, 159);
    }
    return false;
}

static bool lookAtBody(unsigned age)
{
    if (age == 1) {
        playerScriptedPose(-1028587,895221,1280);
        setCamera((CameraPose){-1027317,-1310,895344,-1012244,-2293,888995}, true, 0);
    }
    if (!playerPathTick(&path)) return age == 1;
    CameraVector head = playerHeadPosition(-38);
    setCamera((CameraPose){head.x,head.y,head.z,-1013473,-4218,890224}, false, 0);
    return true;
}

static void releaseCamera(void) { playerSetMapCamera(NULL,0); }

static void resume(bool skipped)
{
    finish(skipped);
    playerResumeSceneCamera(camera,playerRoadHeading(),path.rawDelta,4096);
}

// USA 1.1 NTSC trace, relative to the first camera cut at VBlank
// 12527. Gfx_MapMsg_Draw waits for each XA load (54 and 57 VBlanks)
// before starting the MAP_MSG(27–28) timers of 1.6 and 2.5 seconds.
static const SceneCue bodyLines[] = {{55,154,55},{211,364,211}};
static const Cinematic body = {
    .border = BorderFade,
    .asset = "corpse", .cues = bodyLines, .count = 2, .duration = 364,
    .prepare = approachBody, .advance = lookAtBody, .hidePlayerFrom = 1,
    .release = releaseCamera, .finish = resume
};

unsigned alleySceneFlag(GameState *state)
{
    if (cinematicPlaying(&body)) return 24;
    if (cinematicPlaying(&deadEnd)) return 19;
    if (!cinematicPlaying(&match)) return 0;
    if (darkness >= 100*4096) gameSetEvent(state, 16, true);
    if (lit) gameSetEvent(state, 17, true);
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
            path = (PlayerPath){0};
            stopTime = 0;
            matchStep = FirstLine;
            return &match;
        }
    }
    if (!gameEvent(state, 19) && openingInsideBox(state, 27)) {
        path = (PlayerPath){0};
        stopTime = 0;
        return &deadEnd;
    }
    if (gameEvent(state,16) && !gameEvent(state,24) && openingInsideEdge(state,26)) {
        path = (PlayerPath){0};
        motion = (CameraMotion){0};
        stopTime = 0;
        audioStop(wheel);
        wheel = 0;
        audioSetVolume(ambience,fieldAudioVolume(AlleyAmbience)*13/16);
        return &body;
    }
    // Map_RoomBgmInit uses these four flags for separate score layers.
    for (unsigned i = 0; i < 4; i++)
        if (!gameEvent(state, 20+i) && openingInsideBox(state, 32+i))
            gameSetEvent(state, 20+i, true);
    return NULL;
}
