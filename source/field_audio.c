#include "field_audio.h"
#include "audio.h"
#include <string.h>

typedef struct {
    const char *name;
    unsigned maxBytes;
    uint8_t count;
} BankInfo;

static const BankInfo banks[] = {
    [FxKeys] = {"fxkeys", 72*1024, 10},
    [FxMedals] = {"fxmedals", 32*1024, 2},
    [FxBoiler] = {"fxboiler", 80*1024, 3},
    [FxSlot] = {"fxslot", 20*1024, 2},
    [FxRoof] = {"fxroof", 112*1024, 4},
    [FxOpening] = {"fxopening", 284*1024, 7},
    [FxCafe] = {"fxcafe", 64*1024, 4},
    [FxLocks] = {"fxlocks", 9*1024, 1},
    [FxCommon] = {"fxcommon", 320*1024, 25}
};

typedef struct {
    AudioTone tone;
    const uint8_t *owner;
    uint16_t repeat;
} FieldTone;

static FieldTone tones[ToneCount];
static uint8_t *common, *area;
static FieldBank active;

static FieldBank toneBank(unsigned id)
{
    if (id < DoorOpen) return FxKeys;
    if (id == InsertMedallion || id == TowerChime) return FxMedals;
    if (id == BoilerSwitchSound || id == BoilerStartSound || id == BoilerHum) return FxBoiler;
    if (id == CardSlide || id == CardUnlock) return FxSlot;
    if (id >= DrainBallSound && id <= ValveWaterSound) return FxRoof;
    if (id >= CherylFootstep && id <= WheelCreak) return FxOpening;
    if (id >= CafeDoor && id <= CafeShards) return FxCafe;
    if (id == LockClick) return FxLocks;
    return FxCommon;
}

static uint8_t *loadBank(FieldBank bank, FieldAudioOpen open)
{
    const BankInfo *info = &banks[bank];
    FILE *file = open(info->name);
    if (!file) return NULL;
    struct { char magic[4]; uint32_t bytes; uint16_t count, reserved; } header;
    uint8_t ids[ToneCount];
    uint16_t repeats[ToneCount];
    AudioTone rows[ToneCount];
    uint8_t *pcm = NULL;
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHF2", 4) ||
        header.count != info->count || header.bytes > info->maxBytes ||
        header.reserved || fread(ids, 1, header.count, file) != header.count ||
        fread(repeats, sizeof *repeats, header.count, file) != header.count) goto done;
    for (unsigned i = 0; i < header.count; i++)
        if (ids[i] >= ToneCount || toneBank(ids[i]) != bank || (i && ids[i] <= ids[i-1])) goto done;
    pcm = audioReadBank(file, rows, header.count, header.bytes);
    if (!pcm) goto done;
    // Repeat positions are in PCM samples. The ARM7 takes whole words.
    bool valid = fgetc(file) == EOF && !ferror(file);
    for (unsigned i = 0; i < header.count; i++) {
        unsigned id = ids[i];
        bool loop = id == BoilerHum || id == ValveWaterSound || id == OpeningAmbience ||
                    id == AlleyAmbience || id == WheelCreak;
        if (!!repeats[i] != loop || (repeats[i]&1) || 2u*repeats[i] >= rows[i].bytes) valid = false;
    }
    if (!valid) {
        audioFree(pcm);
        pcm = NULL;
        goto done;
    }
    for (unsigned i = 0; i < header.count; i++) tones[ids[i]] = (FieldTone){rows[i], pcm, repeats[i]};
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
    return fieldAudioMaintain(-1, id, volume);
}

int fieldAudioMaintain(int handle, unsigned id, unsigned volume)
{
    if (!area || id >= ToneCount || tones[id].owner != area || !tones[id].repeat || volume > 127) return -1;
    unsigned repeat = tones[id].repeat;
    const AudioTone *tone = &tones[id].tone;
    return audioMaintainLoop(handle, area, area + tone->offset, tone->bytes-2u*repeat,
                             tone->rate, volume, tone->pan, repeat/2);
}
