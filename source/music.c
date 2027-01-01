// SPDX-License-Identifier: GPL-3.0-only
// Field sequencer adapted from libsd/smf_mid.c and events/bgm_update.c.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "music.h"

enum { MaxSamples = 9, MaxEvents = 3072, MaxPCM = 512*1024, MusicChannels = 10, MaxVoices = 24 };
typedef struct {
    char magic[4];
    uint32_t bytes;
    uint16_t samples, notes, bends, start, end, reserved;
} Header;
typedef struct {
    uint32_t offset, bytes;
    uint16_t repeat, attack, decay, subtract;
} Sample;
typedef struct {
    uint16_t time, length, rate;
    uint8_t sample, layer, volume, pan;
} Note;
typedef struct { uint16_t time, note, rate; } Bend;
_Static_assert(sizeof(Header)==20 && sizeof(Sample)==16 && sizeof(Note)==10 && sizeof(Bend)==6,
               "music bank layout");

static struct {
    char magic[4];
    uint8_t songs[MapOverlayCount];
    uint8_t masks[80];
} catalog;

typedef struct {
    const Note *note;
    int handle;
    unsigned age, envelope, rate, volume;
} Voice;

static struct {
    Header header;
    Sample *bank;
    const Note *notes;
    const Bend *bends;
    const uint8_t *pcm;
    // Keep the phase of muted layers without tying up sound channels.
    Voice voices[MaxVoices];
    unsigned id, time, nextNote, nextBend, layers, speed, duck;
    unsigned gain[9];
    uint32_t last;
    bool started;
    unsigned fadeRemainder, channelLimit;
} score;

bool musicInit(FieldAudioOpen open)
{
    FILE *file = open("music");
    if (!file) return false;
    bool ok = fread(&catalog, sizeof catalog, 1, file) == 1 && !memcmp(catalog.magic,"SHM2",4) &&
              fgetc(file) == EOF && !ferror(file);
    fclose(file);
    return ok;
}

unsigned musicRoomMask(unsigned room)
{
    return room < sizeof catalog.masks ? catalog.masks[room] : 1;
}

void musicStop(void)
{
    audioFree(score.bank);
    memset(&score, 0, sizeof score);
}

static bool readScore(FILE *file)
{
    Header *h = &score.header;
    if (fread(h, sizeof *h, 1, file) != 1 || memcmp(h->magic, "SHMU", 4) ||
        !h->samples || h->samples > MaxSamples || !h->notes || h->notes+h->bends > MaxEvents ||
        h->start >= h->end || !h->bytes || h->bytes > MaxPCM || (h->bytes&3)) return false;
    unsigned tables = h->samples*sizeof(Sample) + h->notes*sizeof(Note) + h->bends*sizeof(Bend);
    tables = (tables+3)&~3u;
    score.bank = malloc(tables+h->bytes);
    if (!score.bank || fread(score.bank, tables+h->bytes, 1, file) != 1) return false;
    score.notes = (const Note *)(score.bank+h->samples);
    score.bends = (const Bend *)(score.notes+h->notes);
    score.pcm = (const uint8_t *)score.bank + tables;
    for (unsigned i = 0; i < h->samples; i++) {
        const Sample *s = &score.bank[i];
        if (((s->offset|s->bytes)&3) || s->offset > h->bytes || s->bytes > h->bytes-s->offset ||
            s->repeat*4u >= s->bytes || !s->attack || s->attack > 32768 || s->decay >= 32768 ||
            s->subtract > 32768 || (s->subtract && s->decay)) return false;
    }
    for (unsigned i = 0; i < h->notes; i++) {
        const Note *n = &score.notes[i];
        if (n->time >= h->end || (i && n->time < n[-1].time) || !n->length || n->rate < 512 ||
            n->sample >= h->samples || n->layer >= 8 || n->volume > 127 || n->pan > 127) return false;
    }
    for (unsigned i = 0; i < h->bends; i++) {
        const Bend *b = &score.bends[i];
        if (b->note >= h->notes || b->rate < 512 || b->time >= h->end ||
            (i && b->time < b[-1].time)) return false;
    }
    DC_FlushRange(score.pcm, h->bytes);
    return true;
}

bool musicSelect(MapOverlay overlay, FieldAudioOpen open)
{
    unsigned song = (unsigned)overlay < MapOverlayCount ? catalog.songs[overlay] : 0;
    return musicSelectSong(song, open);
}

bool musicSelectSong(unsigned song, FieldAudioOpen open)
{
    if (!song || song > 255) return false;
    if (song == score.id) return true;
    musicStop();
    char name[12];
    snprintf(name, sizeof name, "song%u", song);
    FILE *file = open(name);
    if (!file) return false;
    bool valid = readScore(file);
    fclose(file);
    if (!valid) {
        musicStop();
        return false;
    }
    score.id = song;
    score.channelLimit = MusicChannels;
    return true;
}

// Layer zero is the master. A set low bit in the map's flags requests silence.
void musicTarget(unsigned layers, unsigned speed, unsigned duck)
{
    unsigned next = (layers & 1) ? 0 : (layers & 255) | 1;
    if (next != score.layers) score.channelLimit = MusicChannels;
    score.layers = next;
    score.speed = speed;
    score.duck = duck;
}

static void keyOn(const Note *note)
{
    // After a preemption, probe for another free channel on a new note
    // instead of restarting the same displaced sound every score tick.
    if (score.channelLimit < MusicChannels) score.channelLimit++;
    Voice *slot = NULL;
    for (unsigned i = 0; i < MaxVoices; i++) {
        Voice *v = &score.voices[i];
        if (!v->note) { slot = v; break; }
        if (!slot || v->volume < slot->volume) slot = v;
    }
    audioStop(slot->handle);
    *slot = (Voice){.note = note, .rate = note->rate};
}

// At the hardware cap, prefer the onset of a note over a quiet release.
// Retire the displaced tail to prevent the two voices trading slots every tick.
static bool releaseTail(unsigned volume)
{
    Voice *tail = NULL;
    for (unsigned i = 0; i < MaxVoices; i++) {
        Voice *v = &score.voices[i];
        if (v->handle && v->age >= v->note->length && v->volume < volume) {
            tail = v;
            volume = v->volume;
        }
    }
    if (!tail) return false;
    audioStop(tail->handle);
    *tail = (Voice){0};
    return true;
}

static void updateVoice(Voice *v, unsigned master, unsigned *playing)
{
    const Note *n = v->note;
    const Sample *s = &score.bank[n->sample];
    if (v->age < n->length) {
        v->envelope += v->envelope < 24576 ? s->attack : (s->attack+3)/4;
        if (v->envelope > 32768) v->envelope = 32768;
    } else if (s->subtract) {
        v->envelope = v->envelope > s->subtract ? v->envelope-s->subtract : 0;
    } else v->envelope = (v->envelope*s->decay)>>15;

    unsigned gain = n->layer ? master*score.gain[n->layer]>>12 : master;
    unsigned volume = (n->volume*((gain*v->envelope)>>15)+2048)>>12;
    unsigned offset = v->age*v->rate/120; // PCM16 words elapsed at 60 Hz.
    if (v->envelope < 128 && v->age >= n->length) v->note = NULL;
    if (!s->repeat && offset >= s->bytes/4) v->note = NULL;
    if (!v->note || !volume) {
        if (v->handle) {
            audioStop(v->handle);
            v->handle = 0;
            (*playing)--;
        }
    } else if (!v->handle) {
        if (*playing >= score.channelLimit && v->age < n->length && releaseTail(volume)) (*playing)--;
        if (*playing >= score.channelLimit) {
            v->age++;
            return;
        }
        // Start partway through the attack when a layer fades in. Beyond
        // the intro, resume at the authored repeat point.
        if (s->repeat && offset > s->repeat) offset = s->repeat;
        unsigned intro = s->repeat ? s->repeat : offset;
        int handle = audioPlayPriority(AudioMusic, score.bank, score.pcm+s->offset+4*offset,
                                       s->bytes-4*intro, v->rate, volume, n->pan,
                                       s->repeat != 0, intro-offset);
        if (handle > 0) {
            v->handle = handle;
            (*playing)++;
        } else {
            score.channelLimit = *playing;
        }
    } else if (v->handle && v->volume != volume) audioSetVolume(v->handle, volume);
    v->volume = volume;
    v->age++;
}

static void tick(bool menu)
{
    // Accumulate fractional Q12 units across 60 Hz updates.
    score.fadeRemainder += score.speed;
    unsigned fade = score.fadeRemainder / 60;
    score.fadeRemainder %= 60;
    for (unsigned i = 0; i < 9; i++) {
        unsigned current = score.gain[i], target = (score.layers >> i & 1) ? 4096 : 0;
        unsigned step = target ? 2*fade : fade;
        if (i == 8) {
            target = menu && score.duck < 2048 ? 2048 : score.duck;
            step = 17;
        }
        if (current+step < target) current += step;
        else if (target+step < current) current -= step;
        else current = target;
        score.gain[i] = current;
    }
    if (!score.gain[0]) {
        for (unsigned i = 0; i < MaxVoices; i++) {
            audioStop(score.voices[i].handle);
            score.voices[i] = (Voice){0};
        }
        score.time = score.nextNote = score.nextBend = 0;
        return;
    }
    while (score.nextNote < score.header.notes && score.notes[score.nextNote].time <= score.time)
        keyOn(&score.notes[score.nextNote++]);
    while (score.nextBend < score.header.bends && score.bends[score.nextBend].time <= score.time) {
        const Bend *bend = &score.bends[score.nextBend++];
        for (unsigned i = 0; i < MaxVoices; i++) {
            Voice *v = &score.voices[i];
            if (v->note != &score.notes[bend->note] || v->rate == bend->rate) continue;
            v->rate = bend->rate;
            if (v->handle) audioSetRate(v->handle, v->rate);
        }
    }
    unsigned master = score.gain[0]*(4096-score.gain[8])>>12;
    unsigned playing = 0;
    bool displaced = false;
    for (unsigned i = 0; i < MaxVoices; i++) {
        Voice *v = &score.voices[i];
        if (audioOwnsChannel(v->handle)) playing++;
        else if (v->handle) {
            v->handle = 0;
            displaced = true;
        }
    }
    if (displaced) score.channelLimit = playing;
    for (unsigned i = 0; i < MaxVoices; i++)
        if (score.voices[i].note) updateVoice(&score.voices[i], master, &playing);
    // A first note blocked by all 16 hardware channels must be able to
    // start as soon as one frees, even during a sustained chord.
    if (!score.channelLimit) score.channelLimit = 1;
    if (++score.time == score.header.end) {
        score.time = score.header.start;
        score.nextNote = score.nextBend = 0;
    }
}

void musicUpdate(bool menu)
{
    if (!score.id) return;
    uint32_t now = systemCounterGetTicks(), step = systemCounterUsecsToTicks(16667);
    // Bound catch-up after blocking reads and lid sleep. Keep FIFO work on
    // the main thread, including when the simulation is paused in a menu.
    if (!score.started || now-score.last > 8*step) score.last = now-step;
    score.started = true;
    while (now-score.last >= step) {
        score.last += step;
        tick(menu);
    }
}
