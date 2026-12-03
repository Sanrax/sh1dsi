// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S02 event 19 and MAP1_S05 event 2.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include "audio.h"
#include <stdlib.h>
#include "arena.h"
#include "player.h"
#include "split_head.h"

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
static int liftAge = -1, arenaIntroAge = IntroEnd, propClock, fireClock, viewAge;
static int victoryAge = -1, victoryBase;
static bool clearedArena;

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

int arenaLiftBorder(void) { return 6 + (arenaLiftProjection()-224)*13/152; }

void arenaEnter(bool skip)
{
    arenaIntroAge = skip ? IntroEnd : 0;
    propClock = fireClock = 0;
    viewAge = skip ? 128 : 0;
    play(&fireSound, 0);
}

bool arenaCleared(void) { return clearedArena; }
void arenaRestore(bool cleared) { clearedArena = cleared; }

bool arenaIntroActive(void) { return arenaIntroAge < IntroEnd; }

void arenaTick(bool skip)
{
    if (arenaIntroAge < IntroEnd) {
        if (skip && arenaIntroAge >= 94) arenaIntroAge = IntroEnd;
        else arenaIntroAge++;
    } else if (viewAge < 128) viewAge++;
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
    clearedArena = true;
    return true;
}

int arenaCameraBlend(void)
{
    int remaining = 128-viewAge;
    return remaining*remaining/4;
}

bool arenaSearchAvailable(void)
{
    // The original event camera inhibits far watch through the 62 VBlanks
    // after control returns.
    return !arenaIntroActive() && viewAge >= 62;
}

int arenaPropAngle(bool sphere)
{
    return sphere ? -propClock*32768/240 : propClock*32768/1440;
}

void arenaDrawFire(unsigned texture, unsigned palette)
{
    int light = arenaLight();
    if (!light) return;
    // Preserve the original flame tiles and hue changes. Use fewer
    // translucent billboards for the DSi polygon and blend buffers.
    enum { FireParticles = 40 };
    GFX_TEX_FORMAT = texture;
    GFX_PAL_FORMAT = 2*palette;
    for (unsigned i = 0; i < FireParticles; i++) {
        unsigned seed = i*2654435761u;
        unsigned life = (fireClock*31 + (seed >> 17)) & 4095;
        int radius = 280 - (int)life/24;
        int x = -308 + (cosLerp(seed >> 17)*radius >> 12);
        int y = 420 + (int)life*11/24;
        int z = -922 + (sinLerp(seed >> 17)*radius >> 13);
        int half = 180 + (seed >> 24)/2 + life/24;
        int alpha = (4096-(int)life)*light/(4096*270);
        if (alpha < 1) continue;
        if (alpha > 28) alpha = 28;
        int u = (i & 1) ? 64 : 0, v = (i & 2) ? 64 : 0;
        glColor(RGB15(31, 30-life/256, 20-life/256));
        glPolyFmt(POLY_ALPHA(alpha) | POLY_ID(i+1) | POLY_CULL_NONE);
        glBegin(GL_QUADS);
        glTexCoord2t16(u*16, (v+63)*16); glVertex3v16(x-half, y-half, z);
        glTexCoord2t16((u+63)*16, (v+63)*16); glVertex3v16(x+half, y-half, z);
        glTexCoord2t16((u+63)*16, v*16); glVertex3v16(x+half, y+half, z);
        glTexCoord2t16(u*16, v*16); glVertex3v16(x-half, y+half, z);
        glEnd();
    }
}
