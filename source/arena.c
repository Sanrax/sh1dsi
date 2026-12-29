// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S02 event 19 and MAP1_S05 event 2.
// Copyright (C) 2026 shdecompilations
#include "cinematic.h"
#include <nds.h>
#include "game_state.h"
#include "audio.h"
#include <stdlib.h>
#include "arena.h"
#include "player.h"
#include "particles.h"
#include "split_head.h"

const CameraPose arenaIntroView = {80773, -21299, -113049, 80773, -13516, -98304};

enum { LiftEnd = 288, LiftPose = 25, Ignition = 106, LightPeak = 721, IntroEnd = 841,
       DeathBytes = 85*4032, VictoryHold = 90, VictoryDrain = 690, VictoryFade = 33 };
typedef struct {
    uint32_t bytes;
    uint16_t repeat, rate;
    uint8_t volume, reserved[3];
} LoopHeader;
typedef struct {
    LoopHeader format;
    uint8_t *pcm;
    int channel;
} Loop;
_Static_assert(sizeof(LoopHeader) == 12, "arena loop layout");

static Loop liftSound = {.channel = -1}, fireSound = {.channel = -1}, victorySound = {.channel = -1};
static uint8_t *deathPcm;
static int deathChannels[2] = {-1,-1};
static int liftAge = -1, arenaIntroAge = IntroEnd, propClock, fireClock;
static int victoryAge = -1, victoryBase;

static void unload(Loop *loop)
{
    if (loop->channel >= 0) audioStop(loop->channel);
    loop->channel = -1;
    audioFree(loop->pcm);
    loop->pcm = NULL;
}

static bool load(FILE *file, Loop *loop)
{
    unload(loop);
    LoopHeader *h = &loop->format;
    if (fread(h, sizeof *h, 1, file) != 1 || h->bytes > 160*1024 || (h->bytes & 3) ||
        !h->repeat || h->repeat*2u >= h->bytes || (h->repeat & 1) || !h->rate || h->volume > 127)
        return false;
    loop->pcm = malloc(h->bytes);
    if (!loop->pcm || fread(loop->pcm, h->bytes, 1, file) != 1) {
        unload(loop);
        return false;
    }
    DC_FlushRange(loop->pcm, h->bytes);
    return true;
}

static void play(Loop *loop, unsigned volume)
{
    const LoopHeader *h = &loop->format;
    loop->channel = audioPlayOwned(loop->pcm, loop->pcm, h->bytes,
                                    h->rate, volume, 64, true, h->repeat);
}

bool arenaLoadLift(FILE *file) { return playerLoadBoilerDescent(file) && load(file, &liftSound); }
bool arenaLoad(FILE *file)
{
    arenaUnload();
    if (!load(file, &fireSound) || !playerLoadArenaDamage(file)) {
        arenaUnload();
        return false;
    }
    deathPcm = malloc(2*DeathBytes);
    if (!deathPcm || fread(deathPcm, DeathBytes, 2, file) != 2 || !load(file, &victorySound)) {
        arenaUnload();
        return false;
    }
    DC_FlushRange(deathPcm, 2*DeathBytes);
    return true;
}

void arenaUnloadLift(void) { unload(&liftSound); liftAge = -1; }
void arenaUnload(void)
{
    splitHeadUnload();
    unload(&fireSound);
    unload(&victorySound);
    for (unsigned i = 0; i < 2; i++) {
        if (deathChannels[i] >= 0) audioStop(deathChannels[i]);
        deathChannels[i] = -1;
    }
    audioFree(deathPcm);
    deathPcm = NULL;
    arenaIntroAge = IntroEnd;
    victoryAge = -1;
}

void arenaPlayDeath(void)
{
    for (unsigned i = 0; i < 2; i++)
        deathChannels[i] = audioPlayOwned(deathPcm, deathPcm+i*DeathBytes, DeathBytes,
                                          37800, 84, 127*i, false, 0);
}
bool arenaLiftActive(void) { return liftAge >= 0; }

bool arenaStartLift(void)
{
    if (!liftSound.pcm) return false;
    cinematicBorderStart(BorderFade);
    liftAge = 0;
    play(&liftSound, liftSound.format.volume/5);
    return true;
}

bool arenaTickLift(void)
{
    ++liftAge;
    playerTick(0, 0, liftAge < LiftPose ? PlayerMove : PlayerBoilerDescent);
    if (liftAge <= 28 && liftSound.channel >= 0)
        audioSetVolume(liftSound.channel, liftSound.format.volume*(28+liftAge)/112);
    return liftAge >= LiftEnd;
}

int arenaLiftDepth(void)
{
    if (liftAge <= LiftPose) return 0;
    int depth = (liftAge-LiftPose)*27;
    return depth < 7015 ? depth : 7015;
}

int arenaLiftBrightness(void)
{
    if (liftAge <= LiftPose) return 0;
    int t = liftAge-LiftPose;
    return -16*t*t / ((LiftEnd-LiftPose)*(LiftEnd-LiftPose));
}

int arenaLiftProjection(void)
{
    int distance = 224 + liftAge*5/2;
    return distance < 376 ? distance : 376;
}

void arenaEnter(bool skip)
{
    skip = skip || gameEvent(&activeGame, ArenaIntroSeen);
    if (skip) cinematicBorderReset();
    else cinematicBorderStart(BorderForce);
    arenaIntroAge = skip ? IntroEnd : 0;
    propClock = fireClock = 0;
    play(&fireSound, 0);
}

bool arenaCleared(void) { return activeGame.campaignFlags & SplitHeadCleared; }

bool arenaIntroActive(void) { return arenaIntroAge < IntroEnd; }

void arenaTick(bool skip)
{
    if (arenaIntroAge < IntroEnd) {
        bool skipped = skip && arenaIntroAge >= 94;
        arenaIntroAge = skipped ? IntroEnd : arenaIntroAge+1;
        if (arenaIntroAge == IntroEnd) {
            // MAP1_S05 func_800D49AC. Skip bypasses step 5 but both
            // paths release SplitHead_Control_8 at the end of the intro.
            if (!skipped) gameSetEvent(&activeGame, ArenaFireActive, true);
            gameSetEvent(&activeGame, ArenaIntroSeen, true);
            cinematicBorderEnd();
            playerFinishArenaIntro(skipped);
        }
    }
    propClock = (propClock+1)%1440;
    fireClock = (fireClock+1)&4095;
    if ((fireClock & 15) == 0 && fireSound.channel >= 0) {
        int light = arenaLight();
        audioSetVolume(fireSound.channel, fireSound.format.volume*(light > 5670 ? 5670 : light)/11340);
    }
}

int arenaLight(void)
{
    if (victoryAge >= 0) {
        const int bright = victoryBase+1229;
        if (victoryAge < VictoryHold) return victoryBase+1229*victoryAge/VictoryHold;
        int remaining = VictoryHold+VictoryDrain-victoryAge;
        return remaining > 0 ? bright*remaining/VictoryDrain : 0;
    }
    if (arenaIntroAge < Ignition) return 0;
    if (arenaIntroAge < LightPeak) return 9216*(arenaIntroAge-Ignition)/(LightPeak-Ignition);
    if (arenaIntroAge < IntroEnd) return 9216 - 3546*(arenaIntroAge-LightPeak)/(IntroEnd-LightPeak);
    return 5670 + (sinLerp(fireClock*83) >> 4);
}

bool arenaTickVictory(void)
{
    if (victoryAge < 0) {
        // func_800D4D1C clears the fire bit before the victory hold.
        gameSetEvent(&activeGame, ArenaFireActive, false);
        victoryBase = arenaLight();
        victoryAge = 0;
        playerStopMovement();
    }
    arenaTick(false);
    if (++victoryAge == VictoryHold) play(&victorySound, victorySound.format.volume/5);
    int light = arenaLight();
    if (victorySound.channel >= 0)
        audioSetVolume(victorySound.channel, victorySound.format.volume*light/(5*(victoryBase+1229)));
    int fade = victoryAge-VictoryHold-VictoryDrain;
    if (fade > 0) setBrightness(1, -16*fade/VictoryFade);
    if (fade < VictoryFade) return false;
    gameSetEvent(&activeGame, ArenaVictorySeen, true);
    activeGame.campaignFlags |= SplitHeadCleared;
    return true;
}

int arenaPropAngle(bool sphere)
{
    return sphere ? -propClock*32768/240 : propClock*32768/1440;
}

void arenaDrawFire(unsigned texture, unsigned palette)
{
    particlesDrawFire(fireClock, arenaLight(), texture, palette);
}
