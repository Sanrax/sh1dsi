#include <nds.h>
#include <stdlib.h>
#include "audio.h"

enum { Channels = 16 };
static struct {
    const void *owner;
    int handle;
} channels[Channels];
static unsigned generation;

int audioPlayOwned(const void *owner, const void *pcm, uint32_t bytes, uint16_t rate, uint8_t volume,
                   uint8_t pan, bool loop, uint16_t repeat)
{
    int channel = soundPlaySample(pcm, SoundFormat_16Bit, bytes, rate, volume, pan, loop, repeat);
    if (channel < 0 || channel >= Channels) return -1;
    // Keep the sign clear and reserve zero for a released handle.
    if (++generation == (1u << 27)) generation = 1;
    int handle = (int)(generation*Channels+channel);
    channels[channel].owner = owner;
    channels[channel].handle = handle;
    return handle;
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
    if (channel >= 0) soundSetVolume(channel, volume);
}

void audioSetPan(int handle, uint8_t pan)
{
    int channel = ownedChannel(handle);
    if (channel >= 0) soundSetPan(channel, pan);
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
