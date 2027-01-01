#include <nds.h>
#include <stdlib.h>
#include "audio.h"
#include "settings.h"

enum { Channels = 16 };
static struct {
    const void *owner;
    int handle;
    AudioPriority priority;
    uint8_t volume, pan; // Store source values so changes are reversible.
} channels[Channels];
static unsigned generation;
static unsigned musicGain = VolumeSteps, effectsGain = VolumeSteps;
static bool mono;

static unsigned level(AudioPriority priority, unsigned volume)
{
    unsigned gain = priority == AudioMusic ? musicGain : effectsGain;
    return (volume*gain + VolumeSteps/2)/VolumeSteps;
}

void audioMix(bool monaural, unsigned bgm, unsigned se)
{
    if (bgm > VolumeSteps || se > VolumeSteps) return;
    mono = monaural;
    musicGain = bgm;
    effectsGain = se;
    for (unsigned i = 0; i < Channels; i++) {
        if (!channels[i].handle) continue;
        soundSetVolume(i, level(channels[i].priority, channels[i].volume));
        soundSetPan(i, mono ? 64 : channels[i].pan);
    }
}

_Static_assert(sizeof(AudioTone) == 12, "sound bank tone layout");

uint8_t *audioReadBank(FILE *file, AudioTone *tones, unsigned count, unsigned bytes)
{
    if (!bytes || (bytes & 3) || fread(tones, sizeof *tones, count, file) != count) return NULL;
    for (unsigned i = 0; i < count; i++) {
        const AudioTone *tone = &tones[i];
        if (!tone->bytes || !tone->rate || tone->volume > 127 || tone->pan > 127 ||
            ((tone->offset | tone->bytes)&3) || tone->offset > bytes || tone->bytes > bytes-tone->offset)
            return NULL;
    }
    uint8_t *pcm = malloc(bytes);
    if (!pcm) return NULL;
    if (fread(pcm, bytes, 1, file) != 1) {
        free(pcm);
        return NULL;
    }
    DC_FlushRange(pcm, bytes);
    return pcm;
}

// Only music keeps a virtual clock when its hardware channel is lost.
// Under pressure let the quietest backing voice yield. Preserve the last
// music voice and the ordinary dialogue > effect > radio ordering.
static int victim(AudioPriority priority)
{
    if (priority == AudioMusic) return -1;
    int quietest = -1, handle = -1;
    unsigned music = 0, oldest = 0;
    for (unsigned i = 0; i < Channels; i++) {
        if (!channels[i].handle) continue;
        if (channels[i].priority == AudioMusic) {
            music++;
            if (quietest < 0 || channels[i].volume < channels[quietest].volume) quietest = i;
        }
        if (channels[i].priority >= priority) continue;
        unsigned age = (generation - (unsigned)channels[i].handle/Channels) & ((1u<<27)-1);
        if (handle > 0 && (channels[i].priority > channels[handle%Channels].priority ||
            (channels[i].priority == channels[handle%Channels].priority && age <= oldest))) continue;
        handle = channels[i].handle;
        oldest = age;
    }
    if (music > 1) return channels[quietest].handle;
    return handle;
}

int audioPlayPriority(AudioPriority priority, const void *owner, const void *pcm, uint32_t bytes,
                      uint16_t rate, uint8_t volume, uint8_t pan, bool loop, uint16_t repeat)
{
    unsigned gain = level(priority, volume), position = mono ? 64 : pan;
    int channel = soundPlaySample(pcm, SoundFormat_16Bit, bytes, rate, gain, position, loop, repeat);
    if (channel < 0) {
        int handle = victim(priority);
        if (handle < 0) return -1;
        audioStop(handle);
        channel = soundPlaySample(pcm, SoundFormat_16Bit, bytes, rate, gain, position, loop, repeat);
    }
    if (channel < 0 || channel >= Channels) return -1;
    // Keep the sign clear and reserve zero for a released handle.
    if (++generation == (1u << 27)) generation = 1;
    int handle = (int)(generation*Channels+channel);
    channels[channel].priority = priority;
    channels[channel].volume = volume;
    channels[channel].pan = pan;
    channels[channel].owner = owner;
    channels[channel].handle = handle;
    return handle;
}

int audioPlayOwned(const void *owner, const void *pcm, uint32_t bytes, uint16_t rate, uint8_t volume,
                   uint8_t pan, bool loop, uint16_t repeat)
{
    return audioPlayPriority(AudioEffect, owner, pcm, bytes, rate, volume, pan, loop, repeat);
}

int audioPlay(const void *pcm, uint32_t bytes, uint16_t rate, uint8_t volume, uint8_t pan,
              bool loop, uint16_t repeat)
{
    return audioPlayOwned(NULL, pcm, bytes, rate, volume, pan, loop, repeat);
}

static int ownedChannel(int handle)
{
    if (handle <= 0) return -1;
    int channel = handle % Channels;
    return channels[channel].handle == handle ? channel : -1;
}

bool audioOwnsChannel(int handle)
{
    return ownedChannel(handle) >= 0;
}

int audioMaintainLoop(int handle, const void *owner, const void *pcm, uint32_t bytes,
                      uint16_t rate, uint8_t volume, uint8_t pan, uint16_t repeat)
{
    if (!audioOwnsChannel(handle))
        return audioPlayOwned(owner, pcm, bytes, rate, volume, pan, true, repeat);
    unsigned channel = handle % Channels;
    if (channels[channel].volume != volume) audioSetVolume(handle, volume);
    if (channels[channel].pan != pan) audioSetPan(handle, pan);
    return handle;
}

void audioStop(int handle)
{
    int channel = ownedChannel(handle);
    if (channel < 0) return;
    soundKill(channel);
    channels[channel].handle = 0;
}

void audioSetVolume(int handle, uint8_t volume)
{
    int channel = ownedChannel(handle);
    if (channel < 0) return;
    channels[channel].volume = volume;
    soundSetVolume(channel, level(channels[channel].priority, volume));
}

void audioSetRate(int handle, uint16_t rate)
{
    int channel = ownedChannel(handle);
    if (channel >= 0) soundSetFreq(channel, rate);
}

void audioSetPan(int handle, uint8_t pan)
{
    int channel = ownedChannel(handle);
    if (channel < 0) return;
    channels[channel].pan = pan;
    soundSetPan(channel, mono ? 64 : pan);
}

void audioStopOwner(const void *owner)
{
    if (!owner) return;
    bool wait = false;
    for (int i = 0; i < Channels; i++) {
        if (channels[i].owner != owner) continue;
        audioStop(channels[i].handle);
        channels[i].owner = NULL;
        wait = true;
    }
    // libnds queues soundKill on the ARM7 FIFO. A synchronous power
    // request is processed after those sound messages on the same IPC FIFO.
    if (wait) (void)getBatteryLevel();
}

void audioFree(void *buffer)
{
    audioStopOwner(buffer);
    free(buffer);
}
