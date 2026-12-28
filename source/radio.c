// SPDX-License-Identifier: GPL-3.0-only
// Radio voice assignment and attenuation adapted from npc_main.c and sd_call.c.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <string.h>
#include <stdlib.h>
#include "radio.h"
#include "game_state.h"
#include "audio.h"
#include "audio_spatial.h"
#include "enemy.h"

enum { Voices = 2 };
static AudioTone tones[Voices];
static uint16_t repeat[Voices];
static uint8_t *samples;
static CameraVector sourcePosition;
static unsigned sourceLevel;
static struct {
    int handle;
    unsigned slot;
    SpatialMix mix;
} noise[Voices];

bool radioLoad(FILE *file)
{
    struct { char magic[4]; uint32_t bytes; uint16_t repeat[Voices]; } header;
    if (samples || fread(&header, sizeof header, 1, file) != 1 ||
        memcmp(header.magic, "SHRA", 4) || header.bytes > 48*1024) return false;
    uint8_t *pcm = audioReadBank(file, tones, Voices, header.bytes);
    if (!pcm) return false;
    for (unsigned i = 0; i < Voices; i++) {
        if ((header.repeat[i]&1) || 2u*header.repeat[i] >= tones[i].bytes) {
            audioFree(pcm);
            return false;
        }
    }
    memcpy(repeat, header.repeat, sizeof repeat);
    samples = pcm;
    return true;
}

bool radioEnabled(void) { return activeGame.itemToggles & RadioOn; }
bool radioActive(void) { return audioOwnsChannel(noise[0].handle) || audioOwnsChannel(noise[1].handle); }

static void stopVoice(unsigned i)
{
    audioStop(noise[i].handle);
    noise[i].handle = 0;
}

void radioSilence(void)
{
    for (unsigned i = 0; i < Voices; i++) stopVoice(i);
}

void radioSetEnabled(bool on)
{
    if (on) activeGame.itemToggles |= RadioOn;
    else {
        activeGame.itemToggles &= ~RadioOn;
        radioSilence();
    }
}

static void playVoice(unsigned i, SpatialMix mix)
{
    const AudioTone *tone = &tones[i];
    int handle = noise[i].handle;
    if (!audioOwnsChannel(handle)) {
        noise[i].handle = audioPlayPriority(AudioRadio, samples, samples+tone->offset,
                                            tone->bytes-2u*repeat[i], tone->rate,
                                            mix.volume, mix.pan, true, repeat[i]/2);
    } else {
        if (mix.volume != noise[i].mix.volume) audioSetVolume(handle, mix.volume);
        if (mix.pan != noise[i].mix.pan) audioSetPan(handle, mix.pan);
    }
    noise[i].mix = mix;
}

// Sfx_WithFalloffAndPitchPlay. An uncollected radio emits both loops
// from one position and keeps playing while a scene controls the camera.
void radioPlace(CameraVector position, unsigned level)
{
    sourcePosition = position;
    sourceLevel = level > 255 ? 255 : level;
    if (!sourceLevel) radioSilence();
}

void radioSceneTick(int x, int z, const CameraPose *camera)
{
    if (!sourceLevel || !samples) {
        radioSilence();
        return;
    }
    int dx = (sourcePosition.x-x)/16, dz = (sourcePosition.z-z)/16, dy = sourcePosition.y/16;
    unsigned level = 0;
    if (abs(dx)<4096 && abs(dy)<4096 && abs(dz)<4096) {
        unsigned distance = sqrt32(dx*dx+dy*dy+dz*dz);
        if (distance < 4096) level = sourceLevel - sourceLevel*distance/4096;
    }
    for (unsigned i = 0; i < Voices; i++)
        playVoice(i,audioStereoMix(camera,sourcePosition,tones[i].volume,level));
}

static void updateVoice(unsigned i, const EnemyRadioSource *source, const CameraPose *camera, bool interior)
{
    unsigned distance = sqrt32(source->distanceSquared << 8);
    if (!interior) distance /= 2;
    if (distance > 255) distance = 255;
    const AudioTone *tone = &tones[i];
    unsigned volume = tone->volume - tone->volume*distance/255;
    CameraVector position = {source->x, 0, source->z};
    SpatialMix mix = audioStereoMix(camera, position, volume, 255);
    playVoice(i,mix);
    noise[i].slot = source->slot;
}

void radioTick(int x, int z, const CameraPose *camera, bool interior)
{
    if (sourceLevel) {
        radioSceneTick(x,z,camera);
        return;
    }
    if (!radioEnabled() || !samples) return;
    EnemyRadioSource sources[EnemyRadioLimit];
    unsigned count = enemyRadioSources(x, z, interior, sources);
    if (count > EnemyRadioLimit) count = EnemyRadioLimit;
    const EnemyRadioSource *assigned[Voices] = {0};
    unsigned used = 0;
    // Keep both associations while they remain in the nearest three, even
    // when two enemies cross. Fill vacant channels in distance order.
    for (unsigned i = 0; i < Voices; i++) {
        if (noise[i].handle <= 0) continue;
        for (unsigned j = 0; j < count; j++) {
            if (sources[j].slot != noise[i].slot) continue;
            assigned[i] = &sources[j];
            used |= 1u << j;
            break;
        }
    }
    for (unsigned i = 0; i < Voices; i++) {
        for (unsigned j = 0; !assigned[i] && j < count; j++) {
            if (used & (1u<<j)) continue;
            assigned[i] = &sources[j];
            used |= 1u << j;
        }
        if (assigned[i]) updateVoice(i, assigned[i], camera, interior);
        else if (noise[i].handle) stopVoice(i);
    }
}
