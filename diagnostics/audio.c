// Simulate channel reuse and queued ARM7 stops without a DS audio device.
#include "audio.h"
#include <nds.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static int nextChannel;
static unsigned playing, pending, stops, fences, changes;

static void applyStops(void)
{
    playing &= ~pending;
    pending = 0;
}

int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate, uint8_t volume,
                    uint8_t pan, bool loop, uint16_t repeat)
{
    assert(pcm && format == SoundFormat_16Bit && bytes == 8 && rate == 37800);
    assert(volume == 84 && pan <= 127 && !loop && !repeat);
    applyStops();
    if (nextChannel == -2) {
        for (unsigned i = 0; i < 16; i++) {
            if (playing & (1u<<i)) continue;
            playing |= 1u<<i;
            return i;
        }
        return -1;
    }
    if (nextChannel >= 0) playing |= 1u << nextChannel;
    return nextChannel;
}

void soundKill(int channel)
{
    pending |= 1u << channel;
    stops++;
}

void soundSetVolume(int channel, uint8_t volume)
{
    assert(playing & (1u << channel));
    assert(volume == 12);
    changes++;
}

void soundSetPan(int channel, uint8_t pan)
{
    assert(playing & (1u << channel));
    assert(pan == 32);
    changes++;
}

uint32_t getBatteryLevel(void)
{
    applyStops();
    fences++;
    return 0;
}

static void checkBank(void)
{
    const AudioTone tone = {0,8,37800,84,64};
    const uint8_t samples[8] = {1,2,3,4,5,6,7,8};
    for (unsigned fault = 0; fault < 4; fault++) {
        AudioTone stored = tone, loaded;
        if (fault == 1) stored.offset = 4;
        if (fault == 2) stored.rate = 0;
        FILE *file = tmpfile();
        assert(file && fwrite(&stored, sizeof stored, 1, file) == 1);
        assert(fwrite(samples, fault == 3 ? 7 : 8, 1, file) == 1);
        rewind(file);
        uint8_t *pcm = audioReadBank(file, &loaded, 1, sizeof samples);
        if (fault) assert(!pcm);
        else {
            assert(pcm && loaded.bytes == sizeof samples && pcm[7] == 8);
            audioFree(pcm);
        }
        assert(fclose(file) == 0);
    }
}

int main(void)
{
    unsigned char *first = calloc(16, 1), *second = calloc(8, 1);
    assert(first && second);
    nextChannel = 3;
    int obsolete = audioPlayOwned(first, first, 8, 37800, 84, 0, false, 0);
    playing = 0;
    int stillPlaying = audioPlayOwned(second, second, 8, 37800, 84, 0, false, 0);
    audioStop(obsolete);
    audioSetVolume(obsolete, 12);
    audioSetPan(obsolete, 32);
    assert(obsolete != stillPlaying && !stops && !changes);
    audioSetVolume(stillPlaying, 12);
    audioSetPan(stillPlaying, 32);
    assert(changes == 2);

    nextChannel = 4;
    int left = audioPlayOwned(first, first, 8, 37800, 84, 0, false, 0);
    nextChannel = 5;
    audioPlayOwned(first, first+8, 8, 37800, 84, 127, false, 0);
    audioStop(left);
    assert(stops == 1 && !fences && pending == (1u << 4));
    audioFree(first);
    assert(stops == 2 && fences == 1 && !pending && playing == (1u << 3));

    audioStop(stillPlaying);
    nextChannel = 3;
    int replacement = audioPlay(second, 8, 37800, 84, 0, false, 0);
    audioStopOwner(second);
    assert(replacement != stillPlaying && stops == 3 && fences == 1 && playing == (1u << 3));
    audioStop(replacement);
    nextChannel = -1;
    assert(audioPlay(second, 8, 37800, 84, 0, false, 0) == -1);
    audioFree(second);
    assert(!playing && !pending);
    nextChannel = -2;
    unsigned char data[8] = {0};
    int effects[15];
    for (unsigned i = 0; i < 15; i++)
        effects[i] = audioPlay(data, 8, 37800, 84, 64, false, 0);
    int radio = audioPlayPriority(AudioRadio, data, data, 8, 37800, 84, 64, false, 0);
    assert(playing == 65535 && audioOwnsChannel(radio));
    assert(audioPlayPriority(AudioRadio, data, data, 8, 37800, 84, 64, false, 0) < 0);
    int effect = audioPlay(data, 8, 37800, 84, 64, false, 0);
    assert(!audioOwnsChannel(radio) && audioOwnsChannel(effect));
    assert(audioPlay(data, 8, 37800, 84, 64, false, 0) < 0);
    for (int side = 0; side < 2; side++) {
        int voice = audioPlayPriority(AudioDialogue, data, data, 8, 37800, 84, 127*side, false, 0);
        assert(!audioOwnsChannel(effects[side]) && audioOwnsChannel(voice));
    }
    audioStop(radio);
    audioStopOwner(data);
    assert(playing == 65532 && audioOwnsChannel(effect) && audioOwnsChannel(effects[2]));
    checkBank();
    puts("Verified bank bounds, stale handles and release before reuse.");
}
