// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S06 event 4. Original event copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "boiler_return.h"
#include "collision.h"
#include "glyph.h"
#include "lighting.h"

enum { Reveal = 121, StartAmbience = 346, SecondShot = 612, FlashlightOn = 675, ReturnEnd = 1485 };
static const struct {
    int begin, end;
} subtitles[] = {{251, 344}, {437, 610}, {738, 954}, {954, 1140}, {1140, 1356}};
static const struct {
    int begin;
    unsigned channelBytes;
} voices[] = {{173, 48*4032}, {465, 42*4032}};
static const CameraPose views[] = {
    {92037, -14049, -53002, 88432, -6225, -66928},
    {90562, -21217, -83763, 86999, -9830, -72540}
};
static struct {
    uint16_t palette[16];
    Glyph glyphs[32];
    unsigned count;
} dialogue[sizeof subtitles / sizeof *subtitles];
static int returnAge = -1, displayed = -1;
static uint8_t *voiceSamples;
static int channels[] = {-1, -1};
static struct {
    uint32_t bytes;
    uint16_t repeat, rate;
    uint8_t volume, reserved[3];
} ambience;
_Static_assert(sizeof ambience == 12, "boiler sound layout");
static uint8_t *hum;
static int humChannel = -1;
static unsigned humVolume;

void boilerAmbienceUnload(void)
{
    if (humChannel >= 0) soundKill(humChannel);
    humChannel = -1;
    free(hum);
    hum = NULL;
}

bool boilerAmbienceLoad(FILE *file)
{
    // Returning from the stairs keeps the same sample and playback position.
    if (hum) return fseek(file, sizeof ambience+ambience.bytes, SEEK_CUR) == 0;
    if (fread(&ambience, sizeof ambience, 1, file) != 1 ||
        !ambience.bytes || ambience.bytes > 64*1024 || (ambience.bytes & 3) ||
        !ambience.repeat || (ambience.repeat & 1) || 2u*ambience.repeat >= ambience.bytes ||
        !ambience.rate || ambience.volume > 127) return false;
    hum = malloc(ambience.bytes);
    if (!hum || fread(hum, ambience.bytes, 1, file) != 1) {
        boilerAmbienceUnload();
        return false;
    }
    DC_FlushRange(hum, ambience.bytes);
    return true;
}

void boilerAmbienceUpdate(void)
{
    if (!hum || (returnAge >= 0 && returnAge < StartAmbience)) return;
    // MAP1_S06 ramps to 0.15 attenuation before the second voice cue.
    int attenuation = 614;
    if (roomCurrent() == BasementStair) {
        Checkpoint pose;
        playerSavePose(&pose);
        attenuation = 1024 - collisionFloor(pose.x, pose.z).height/5;
    } else if (returnAge >= StartAmbience && returnAge < StartAmbience+90) {
        attenuation = 614*(returnAge-StartAmbience)/90;
    }
    unsigned volume = ambience.volume*(255-(attenuation >> 4))/255;
    if (humChannel < 0) {
        humChannel = soundPlaySample(hum, SoundFormat_16Bit, ambience.bytes-2u*ambience.repeat,
                                     ambience.rate, volume, 64, true, ambience.repeat/2);
    } else if (volume != humVolume) {
        soundSetVolume(humChannel, volume);
    }
    humVolume = volume;
}

bool boilerReturnStart(FILE *file)
{
    char magic[4];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHBR", 4))
        return false;
    for (unsigned i = 0; i < sizeof dialogue / sizeof *dialogue; i++) {
        uint16_t counts[2];
        if (fread(counts, sizeof counts, 1, file) != 1 || counts[0] != counts[1] ||
            !counts[0] || counts[0] > sizeof dialogue[i].glyphs / sizeof *dialogue[i].glyphs ||
            fread(dialogue[i].palette, sizeof dialogue[i].palette, 1, file) != 1 ||
            !glyphsRead(file, dialogue[i].glyphs, counts[0])) return false;
        dialogue[i].count = counts[0];
    }
    unsigned bytes = 2*(voices[0].channelBytes+voices[1].channelBytes);
    voiceSamples = malloc(bytes);
    if (!voiceSamples || fread(voiceSamples, bytes, 1, file) != 1 || fgetc(file) != EOF || ferror(file)) {
        free(voiceSamples);
        voiceSamples = NULL;
        return false;
    }
    DC_FlushRange(voiceSamples, bytes);
    returnAge = 0;
    displayed = -1;
    playerScriptedPose(88268, -59881, 2048);
    lightingExtinguishFlashlight();
    return true;
}

bool boilerReturnActive(void)
{
    return returnAge >= 0;
}

CameraPose boilerReturnView(void)
{
    return views[returnAge >= SecondShot];
}

static void stopVoices(void)
{
    for (unsigned side = 0; side < 2; side++) {
        if (channels[side] >= 0) soundKill(channels[side]);
        channels[side] = -1;
    }
}

bool boilerReturnTick(bool skip)
{
    // VBlank intervals measured from the start of MAP1_S06's event.
    if (++returnAge >= ReturnEnd || (skip && returnAge >= Reveal)) {
        stopVoices();
        free(voiceSamples);
        voiceSamples = NULL;
        playerScriptedPose(87859, -62504, 2048);
        lightingEnableFlashlight();
        setBrightness(1, 0);
        returnAge = -1;
        return true;
    }
    if (returnAge <= Reveal)
        setBrightness(1, -16*(Reveal-returnAge)/Reveal);
    if (returnAge == SecondShot) playerScriptedPose(87859, -62504, 2048);
    if (returnAge == FlashlightOn) lightingEnableFlashlight();
    for (unsigned i = 0; i < sizeof voices / sizeof *voices; i++) {
        if (returnAge != voices[i].begin) continue;
        stopVoices();
        unsigned bytes = voices[i].channelBytes;
        const uint8_t *pcm = voiceSamples+i*2*voices[0].channelBytes;
        for (unsigned side = 0; side < 2; side++)
            channels[side] = soundPlaySample(pcm+side*bytes, SoundFormat_16Bit,
                                             bytes, 37800, 84, 127*side, false, 0);
    }
    return playerTick(0, 0, PlayerMove) || returnAge == SecondShot;
}

void boilerReturnDrawSubtitle(int bg)
{
    int line = -1;
    for (unsigned i = 0; i < sizeof subtitles / sizeof *subtitles; i++)
        if (returnAge >= subtitles[i].begin && returnAge < subtitles[i].end) line = i;
    if (line == displayed) return;
    displayed = line;
    if (line < 0) {
        bgHide(bg);
        return;
    }
    uint16_t *pixels = bgGetGfxPtr(bg);
    dmaFillHalfWords(0, pixels, 256*192);
    glyphsDraw(pixels, dialogue[line].glyphs, dialogue[line].count);
    for (unsigned i = 1; i < 16; i++) BG_PALETTE[i] = dialogue[line].palette[i] & 0x7fff;
    bgShow(bg);
}
