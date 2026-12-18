// Run from the converted asset directory. The host mixer tracks PCM lifetime.
#include <assert.h>
#include <nds.h>
#include <string.h>
#include "field_audio.h"
#include "audio.h"

static unsigned starts, stops, fences, opens, channel, expectedRepeat;
static bool invalid;
static const void *pending[16];

int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate,
                    uint8_t volume, uint8_t pan, bool loop, uint16_t repeat)
{
    assert(pcm && format == SoundFormat_16Bit && bytes && rate && volume <= 127 && pan <= 127);
    assert(loop == !!expectedRepeat && repeat == expectedRepeat);
    starts++;
    pending[channel] = pcm;
    return channel;
}

void soundKill(int id)
{
    assert(pending[id]);
    stops++;
}

uint32_t getBatteryLevel(void)
{
    // A real ARM7 may read the last sample before processing the stop.
    for (unsigned i = 0; i < 16; i++) {
        if (!pending[i]) continue;
        volatile uint8_t first = *(const uint8_t *)pending[i];
        (void)first;
    }
    pending[1] = pending[2] = pending[3] = NULL;
    fences++;
    return 0;
}

void soundSetVolume(int id, uint8_t volume) { (void)id; (void)volume; }
void soundSetPan(int id, uint8_t pan) { (void)id; (void)pan; }

static FILE *openBank(const char *name)
{
    char path[32];
    snprintf(path, sizeof path, "%s.dat", invalid ? "fxslot" : name);
    opens++;
    return fopen(path, "rb");
}

int main(void)
{
    assert(fieldAudioInit(openBank) && opens == 1);
    fieldAudioPlay(DoorOpen);
    fieldAudioPlay(0);
    assert(starts == 1);
    channel = 1;
    assert(fieldAudioSelect(FxKeys, openBank));
    fieldAudioPlay(0);
    assert(starts == 2);
    assert(fieldAudioSelect(FxKeys, openBank) && opens == 2 && stops == 0);
    assert(fieldAudioSelect(FxBoiler, openBank) && stops == 1 && fences == 1);
    fieldAudioPlay(0);
    assert(starts == 2 && fieldAudioLoop(ValveWaterSound, 40) < 0);
    expectedRepeat = 140;
    assert(fieldAudioLoop(BoilerHum, 40) > 0);
    assert(fieldAudioSelect(FxRoof, openBank) && stops == 2 && fences == 2);
    expectedRepeat = 70;
    assert(fieldAudioLoop(ValveWaterSound, 0) > 0);
    expectedRepeat = 0;
    invalid = true;
    assert(!fieldAudioSelect(FxMedals, openBank) && stops == 3 && fences == 3);
    assert(!fieldAudioVolume(ValveWaterSound) && !fieldAudioVolume(TowerChime));
    invalid = false;
    assert(fieldAudioSelect(FxMedals, openBank));
    fieldAudioPlay(TowerChime);
    assert(fieldAudioSelect(FxSlot, openBank) && stops == 4);
    fieldAudioPlay(CardSlide);
    assert(fieldAudioSelect(FxNone, openBank) && stops == 5);
    assert(fieldAudioVolume(DoorOpen) && !fieldAudioVolume(CardSlide));
    fieldAudioReset();
    assert(stops == 6 && fences == 6 && starts == 6);
    assert(fieldAudioSelect(FxOpening, openBank));
    expectedRepeat = 42;
    assert(fieldAudioVolume(CherylGate) == 107);
    assert(fieldAudioVolume(OpeningAmbience) == 60);
    assert(fieldAudioLoop(OpeningAmbience, 60) > 0);
    assert(fieldAudioLoop(CherylGate, 60) < 0);
    channel=2;
    expectedRepeat=9940;
    assert(fieldAudioVolume(AlleyAmbience)==27);
    assert(fieldAudioLoop(AlleyAmbience, 23) > 0);
    channel=3;
    expectedRepeat=56;
    assert(fieldAudioLoop(WheelCreak, 31) > 0);
    assert(fieldAudioSelect(FxNone, openBank) && stops == 9 && fences == 7);
    assert(fieldAudioSelect(FxCafe, openBank));
    expectedRepeat=0;
    for (unsigned i=CafeDoor; i<=CafeShards; i++) {
        channel=i-CafeDoor;
        assert(fieldAudioVolume(i));
        fieldAudioPlay(i);
    }
    assert(fieldAudioSelect(FxNone, openBank) && stops==13 && fences==8);
    puts("Verified field bank ownership, reuse, loop offsets, invalid bank rollback and common retention.");
}
