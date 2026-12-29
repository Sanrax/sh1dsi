// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S02 event 19 and MAP1_S05 event 2.
// Copyright (C) 2026 shdecompilations
#include "cinematic.h"
#include <nds.h>
#include "game_state.h"
#include "field_random.h"
#include "audio.h"
#include <stdlib.h>
#include "arena.h"
#include "player.h"
#include "particles.h"
#include "split_head.h"

const CameraPose arenaIntroView = {80773, -21299, -113049, 80773, -13516, -98304};

// USA 1.1 func_800D49AC enters steps 3 and 4 at ticks 95 and 104.
// In the light ramps each world update spans three NTSC ticks.
enum { LiftEnd = 288, LiftPose = 25, SkipFrom = 95, Ignition = 104, IntroStep = 3,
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
static int liftAge = -1, arenaIntroAge, propClock, fireClock;
static enum { IntroOff, Brightening, Dimming, ReleaseCamera } intro;
static int victoryAge = -1, victoryBase;
// DSi uses one arena stream for world lighting and hit variation. The
// original shares it with other overlays and particle generation too.
uint32_t arenaRandomState;
static struct {
    unsigned fraction;
    int phase[2], rate[2], amplitude, light;
} flame;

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
    intro = IntroOff;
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
    intro = skip ? IntroOff : Brightening;
    arenaIntroAge = 0;
    arenaRandomState = 0;
    // MAP1_S05 Map_WorldObjectsInit, D_800D86F8 through D_800D86FE.
    flame.fraction = 0;
    flame.phase[0] = flame.phase[1] = 0;
    flame.rate[0] = flame.rate[1] = 64;
    flame.amplitude = 48;
    flame.light = skip ? 5670 : 0;
    propClock = fireClock = 0;
    play(&fireSound, 0);
}

bool arenaCleared(void) { return activeGame.campaignFlags & SplitHeadCleared; }

bool arenaIntroActive(void) { return intro != IntroOff; }

// MAP1_S05 func_800D49AC steps 4 and 5. Use the original strict
// thresholds and truncate the Q12 increment once per world update.
static void introLight(int dt)
{
    if (intro == Brightening) {
        flame.light += (dt*921) >> 12; // 0.225
        if (flame.light > 9216) {
            flame.light = 9216;
            intro = Dimming;
        }
    } else if (intro == Dimming) {
        flame.light -= (dt*1843) >> 12; // 0.45
        if (flame.light < 5670) {
            gameSetEvent(&activeGame, ArenaFireActive, true);
            intro = ReleaseCamera;
        }
    }
}

// Map_WorldObjectsUpdate. Rng_Rand16 supplies the high 15 bits. The
// envelope resets its phase before sampling, the carrier keeps its overshoot.
static void tickFlame(int dt)
{
    flame.phase[0] += dt;
    if (flame.phase[0]*flame.rate[0] >= 64*4096) {
        flame.phase[0] = 0;
        flame.rate[0] = 32 + ((fieldRandomNext(&arenaRandomState)>>17) & 63);
        flame.amplitude = 32 + ((fieldRandomNext(&arenaRandomState)>>17) & 31);
    }
    // USA 1.1 at 0x800D54A0 loads 2(s1), the previous carrier phase.
    // The pinned decompilation uses phase 0 here. Only its rate and
    // amplitude reset use the first accumulator on the disc.
    int modulation = flame.amplitude * sinLerp(flame.phase[1]*8) >> 12;
    flame.phase[1] += dt;
    int angle = flame.phase[1]*flame.rate[1] >> 6;
    if (angle >= 4096) {
        flame.phase[1] = 0;
        flame.rate[1] = 32 + ((fieldRandomNext(&arenaRandomState)>>17) & 63);
        angle &= 4095;
    }
    // Q12(1.35), Q12(0.9), Q12(0.6). Light is sampled more than once
    // per frame by the scenery, fire particles and sound mixer.
    flame.light = 5529 + (((3686 + ((modulation*2457) >> 12)) * sinLerp(angle*8)) >> 15);
}

void arenaTick(bool skip)
{
    bool ignite = false;
    if (arenaIntroActive()) {
        ++arenaIntroAge;
        bool skipped = skip && arenaIntroAge >= SkipFrom;
        bool update = arenaIntroAge > Ignition && (arenaIntroAge-Ignition)%IntroStep == 0;
        if (skipped || (update && intro == ReleaseCamera)) {
            // Skip bypasses step 5. Both paths release SplitHead_Control_8.
            flame.light = 5670;
            intro = IntroOff;
            gameSetEvent(&activeGame, ArenaIntroSeen, true);
            cinematicBorderEnd();
            playerFinishArenaIntro(skipped);
        } else if (update) {
            // DSi simulation uses the nominal Q12 delta, independent of draw stalls.
            introLight(IntroStep*68);
            ignite = intro == ReleaseCamera;
        }
    }
    if (ignite) {
        // Map_WorldObjectsUpdate consumes the entire last dimming step.
        tickFlame(IntroStep*68);
    } else if (gameEvent(&activeGame, ArenaFireActive)) {
        flame.fraction += 16683*4096;
        tickFlame(flame.fraction/1000000);
        flame.fraction %= 1000000;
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
    return flame.light;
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
