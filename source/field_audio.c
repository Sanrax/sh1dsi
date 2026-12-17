#include "field_audio.h"
#include "audio.h"
#include <string.h>

typedef struct {
    const char *name;
    unsigned maxBytes;
    uint8_t count, loop;
} BankInfo;

static const BankInfo banks[] = {
    [FxKeys] = {"fxkeys", 72*1024, 10},
    [FxMedals] = {"fxmedals", 32*1024, 2},
    [FxBoiler] = {"fxboiler", 80*1024, 3, BoilerHum},
    [FxSlot] = {"fxslot", 20*1024, 2},
    [FxRoof] = {"fxroof", 112*1024, 4, ValveWaterSound},
    [FxOpening] = {"fxopening", 84*1024, 3, OpeningAmbience},
    [FxCommon] = {"fxcommon", 320*1024, 25}
};

typedef struct {
    AudioTone tone;
    const uint8_t *owner;
} FieldTone;

static FieldTone tones[ToneCount];
static uint8_t *common, *area;
static FieldBank active;
static uint16_t repeat;

static FieldBank toneBank(unsigned id)
{
    if (id < DoorOpen) return FxKeys;
    if (id == InsertMedallion || id == TowerChime) return FxMedals;
    if (id == BoilerSwitchSound || id == BoilerStartSound || id == BoilerHum) return FxBoiler;
    if (id == CardSlide || id == CardUnlock) return FxSlot;
    if (id >= DrainBallSound && id <= ValveWaterSound) return FxRoof;
    if (id >= CherylFootstep && id <= OpeningAmbience) return FxOpening;
    return FxCommon;
}

static uint8_t *loadBank(FieldBank bank, FieldAudioOpen open)
{
    const BankInfo *info = &banks[bank];
    FILE *file = open(info->name);
    if (!file) return NULL;
    struct { char magic[4]; uint32_t bytes; uint16_t count, loop; } header;
    uint8_t ids[ToneCount];
    AudioTone rows[ToneCount];
    uint8_t *pcm = NULL;
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHFX", 4) ||
        header.count != info->count || header.bytes > info->maxBytes ||
        (header.loop & 1) || (!!header.loop != !!info->loop) ||
        fread(ids, 1, header.count, file) != header.count) goto done;
    for (unsigned i = 0; i < header.count; i++)
        if (ids[i] >= ToneCount || toneBank(ids[i]) != bank || (i && ids[i] <= ids[i-1])) goto done;
    pcm = audioReadBank(file, rows, header.count, header.bytes);
    if (!pcm) goto done;
    // Looping banks place the loop last. Offsets on disc are in PCM samples.
    if (fgetc(file) != EOF || ferror(file) ||
        (info->loop && (ids[header.count-1] != info->loop ||
                        2u*header.loop >= rows[header.count-1].bytes))) {
        audioFree(pcm);
        pcm = NULL;
        goto done;
    }
    for (unsigned i = 0; i < header.count; i++) tones[ids[i]] = (FieldTone){rows[i], pcm};
    if (bank != FxCommon) repeat = header.loop;
done:
    fclose(file);
    return pcm;
}

bool fieldAudioInit(FieldAudioOpen open)
{
    if (!common) common = loadBank(FxCommon, open);
    return common != NULL;
}

static void releaseArea(void)
{
    if (!area) return;
    for (unsigned i = 0; i < ToneCount; i++)
        if (tones[i].owner == area) tones[i] = (FieldTone){0};
    audioFree(area);
    area = NULL;
    active = FxNone;
    repeat = 0;
}

bool fieldAudioSelect(FieldBank bank, FieldAudioOpen open)
{
    if ((unsigned)bank >= FxCommon) return false;
    if (bank == active) return true;
    releaseArea();
    if (bank == FxNone) return true;
    area = loadBank(bank, open);
    if (!area) return false;
    active = bank;
    return true;
}

void fieldAudioReset(void)
{
    releaseArea();
    audioStopOwner(common);
}

void fieldAudioPlay(int id)
{
    if ((unsigned)id >= ToneCount) return;
    fieldAudioPlayMixed(id, tones[id].tone.volume, tones[id].tone.pan);
}

void fieldAudioPlayMixed(unsigned id, unsigned volume, unsigned pan)
{
    if (id >= ToneCount || !tones[id].owner || volume > 127 || pan > 127) return;
    const FieldTone *sound = &tones[id];
    const AudioTone *tone = &sound->tone;
    audioPlayOwned(sound->owner, sound->owner + tone->offset, tone->bytes,
                   tone->rate, volume, pan, false, 0);
}

unsigned fieldAudioVolume(unsigned id)
{
    return id < ToneCount ? tones[id].tone.volume : 0;
}

int fieldAudioLoop(unsigned id, unsigned volume)
{
    if (!area || !repeat || id != banks[active].loop || volume > 127) return -1;
    const AudioTone *tone = &tones[id].tone;
    return audioPlayOwned(area, area + tone->offset, tone->bytes-2u*repeat,
                          tone->rate, volume, tone->pan, true, repeat/2);
}
