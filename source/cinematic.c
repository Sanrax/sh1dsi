// SPDX-License-Identifier: GPL-3.0-only
// Field event timing follows the USA 1.1 map scripts. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "cinematic.h"

enum { MaxPages = 44, MaxLetters = 80, MaxChannelBytes = 113*4032, ReadBudget = 16*1024 };
typedef struct { uint16_t palette[16]; unsigned first, count; } Page;
static struct {
    const Cinematic *scene;
    unsigned age, page, pageAt, cueStart;
    unsigned pressed;
    bool showFull, holdClock, waitingForStep;
    Caption caption;
    Page pages[MaxPages];
    Glyph *letters;
    FILE *speech;
    uint32_t bytes[MaxPages];
    unsigned voices, nextVoice, voiceRead, voiceAt[MaxPages];
    uint8_t *buffer[2];
    int channels[2];
} playback;

static void releaseDialogue(void)
{
    if (playback.speech) fclose(playback.speech);
    audioFree(playback.buffer[0]);
    audioFree(playback.buffer[1]);
    free(playback.letters);
    memset(&playback, 0, sizeof playback);
}

static bool readPage(FILE *file, Page *page, unsigned first, unsigned remaining)
{
    uint16_t counts[2];
    if (fread(counts, sizeof counts, 1, file) != 1 || !counts[0] || counts[0] != counts[1] ||
        counts[0] > MaxLetters || counts[0] > remaining ||
        fread(page->palette, sizeof page->palette, 1, file) != 1 ||
        !glyphsRead(file, playback.letters+first, counts[0])) return false;
    page->first = first;
    page->count = counts[0];
    return true;
}

// SysState_ReadMessage_Update waits for Gfx_MapMsg_Draw to accept
// input on the completed page. These inspections have no audio timer.
static const Cinematic message = {
    .inspection=true, .count=1, .complete=cinematicReadLine
};

bool cinematicMessage(FILE *file)
{
    if (playback.scene) return false;
    playback.letters = malloc(MaxLetters*sizeof(Glyph));
    if (!playback.letters || !readPage(file,playback.pages,0,MaxLetters)) {
        releaseDialogue();
        return false;
    }
    playback.scene = &message;
    playback.page = message.count;
    return true;
}

bool cinematicInspecting(void) { return playback.scene && playback.scene->inspection; }
bool cinematicReading(void)
{
    const Cinematic *scene = playback.scene;
    return scene && scene->count && (!scene->cues || scene->prompts);
}

unsigned cinematicButtons(void)
{
    if (playback.scene && playback.scene->buttons) return playback.scene->buttons;
    return cinematicReading() ? KEY_A | KEY_B | KEY_START : KEY_START;
}

// Gfx_MapMsg_Draw for an untimed message. A press during rollout shows
// the rest of the page. Only a new press on a completed page dismisses it.
bool cinematicPrompt(unsigned i)
{
    if (!playback.scene || i >= playback.scene->count) return false;
    if (i != playback.page) {
        playback.page = i;
        playback.pageAt = playback.age;
        playback.showFull = false;
    } else if (playback.pressed && playback.pageAt != playback.age) {
        const Page *p = &playback.pages[i];
        if (playback.showFull ||
            glyphsVisible(playback.letters+p->first,p->count,playback.age-playback.pageAt-1) == p->count) {
            const Cinematic *scene = playback.scene;
            playback.page = scene->count;
            if (scene->prompts == i+1 && scene->cues) {
                // Event_DisplayMapMsgWithAudio starts on the next update.
                playback.cueStart = playback.age;
                playback.page = scene->prompts;
                playback.showFull = false;
                for (unsigned v = 0; v < playback.voices; v++)
                    playback.voiceAt[v] += playback.age;
            }
            return true;
        }
        playback.showFull = true;
    }
    return false;
}

void cinematicDismissPrompt(void) { playback.page = playback.scene->count; }
bool cinematicReadLine(void) { return cinematicPrompt(0); }

static bool readDialogue(const Cinematic *scene, FILE *file)
{
    struct { char magic[4]; uint16_t pages, voices; } h;
    if (fread(&h, sizeof h, 1, file) != 1 || memcmp(h.magic, "SHDL", 4) ||
        h.pages != scene->count || h.pages > MaxPages || h.voices > h.pages ||
        (scene->prompts && (!scene->cues || !scene->complete || scene->prompts >= h.pages)) ||
        fread(playback.bytes, sizeof(uint32_t), h.voices, file) != h.voices) return false;

    // Check that each buffer can be filled between cues. For a manual
    // opening, prefetch during the prompt and check readiness at playback.
    unsigned capacity[2] = {0}, audioBytes = 0, previous = 0;
    for (unsigned i = 0; scene->cues && i+scene->prompts < h.pages; i++) {
        const SceneCue *cue = &scene->cues[i];
        if (cue->end > scene->duration || cue->begin >= cue->end ||
            (i && cue->begin < cue[-1].end)) return false;
        if (!cue->voice) continue;
        unsigned index = playback.voices++;
        if (index >= h.voices || cue->voice <= previous || cue->voice >= scene->duration) return false;
        unsigned size = playback.bytes[index];
        if (!size || (size&3) || size > MaxChannelBytes ||
            ((index || !scene->prompts) && 2*size > (cue->voice-previous)*ReadBudget))
            return false;
        if (2*size > capacity[index&1]) capacity[index&1] = 2*size;
        playback.voiceAt[index] = previous = cue->voice;
        audioBytes += 2*size;
    }
    if (playback.voices != h.voices) return false;
    long offset = ftell(file);
    if (offset < 0 || fseek(file, 0, SEEK_END)) return false;
    long end = ftell(file);
    // Each subtitle has two counts and a 16-colour palette.
    if (end < offset || (unsigned long)(end-offset) < audioBytes) return false;
    long bytes = end-offset-(long)audioBytes-36*h.pages;
    if (bytes <= 0 || (unsigned long)bytes > h.pages*MaxLetters*sizeof(Glyph) ||
        bytes%sizeof(Glyph) || fseek(file, offset, SEEK_SET)) return false;
    playback.letters = malloc(bytes);
    if (!playback.letters) return false;
    unsigned remaining = bytes/sizeof(Glyph), first = 0;
    for (unsigned i = 0; i < h.pages; i++) {
        Page *page = &playback.pages[i];
        if (!readPage(file,page,first,remaining)) return false;
        first += page->count;
        remaining -= page->count;
    }
    if (remaining) return false;
    for (unsigned i = 0; i < 2; i++)
        if (capacity[i] && !(playback.buffer[i] = malloc(capacity[i]))) return false;
    return true;
}

// Screen_CutsceneCameraStateUpdate, USA 1.1. Keep the Q12 clock outside
// playback so the camera can return to gameplay after the script releases it.
static struct {
    unsigned shade, fraction;
    bool fadingOut, scriptedLens, active;
} border;

void cinematicBorderStart(SceneBorder mode)
{
    if (mode == BorderNone) return;
    border.active = true;
    border.fadingOut = false;
    border.scriptedLens = mode == BorderTrackFade || mode == BorderTrackForce;
    if (mode == BorderForce || mode == BorderTrackForce) border.shade = 4095;
}

void cinematicBorderEnd(void)
{
    if (!border.active) return;
    border.shade = 4095;
    border.fadingOut = true;
}

void cinematicBorderReset(void) { memset(&border, 0, sizeof border); }
unsigned cinematicBorderShade(void) { return border.shade; }
bool cinematicBorderZoom(void) { return border.active && !border.scriptedLens; }

bool cinematicBorderTick(void)
{
    if (!border.active || (!border.fadingOut && border.shade == 4095)) return false;
    border.fraction += 16683*4096;
    unsigned delta = border.fraction / 1000000;
    border.fraction %= 1000000;
    if (border.fadingOut) {
        if (border.shade <= delta) cinematicBorderReset();
        else border.shade -= delta;
    } else {
        border.shade += delta;
        if (border.shade > 4095) border.shade = 4095;
    }
    return true;
}

bool cinematicStart(const Cinematic *scene, SceneOpen open)
{
    if (playback.scene) return false;
    if (scene->asset) {
        playback.speech = open(scene->asset);
        if (!playback.speech || !readDialogue(scene, playback.speech)) {
            releaseDialogue();
            return false;
        }
    } else if (scene->count) return false;
    playback.scene = scene;
    if (!scene->cues || scene->prompts) playback.page = scene->count;
    cinematicBorderStart(scene->border);
    if (scene->reveal) setBrightness(1, -16);
    return true;
}

bool cinematicActive(void) { return playback.scene != NULL; }
bool cinematicHidesPlayer(void)
{
    const Cinematic *scene = playback.scene;
    return scene && scene->hidePlayerFrom && playback.age >= scene->hidePlayerFrom;
}
bool cinematicOwnsCamera(void)
{
    const Cinematic *scene = playback.scene;
    return scene && scene->view && (!scene->viewUntil || playback.age < scene->viewUntil);
}
bool cinematicPlaying(const Cinematic *scene) { return playback.scene == scene; }
unsigned cinematicAge(void) { return playback.age; }
void cinematicHoldClock(void) { playback.holdClock = true; }

bool cinematicPrepareStep(bool advanced)
{
    playback.waitingForStep = !advanced;
    return advanced;
}

const CameraVector *cinematicStreamCenter(void)
{
    return playback.scene ? playback.scene->streamCenter : NULL;
}
CameraPose cinematicView(void) { return playback.scene->view(); }
int cinematicProjection(void) { return playback.scene->projection ? playback.scene->projection() : 376; }

static void releaseScene(void)
{
    if (playback.scene->release) playback.scene->release();
    releaseDialogue();
}

void cinematicCancel(void)
{
    if (!playback.scene) return;
    if (playback.scene->border) cinematicBorderReset();
    releaseScene();
}

static bool advanceVoice(void)
{
    unsigned index = playback.nextVoice;
    if (index == playback.voices) return true;
    unsigned bytes = playback.bytes[index], remaining = 2*bytes-playback.voiceRead;
    uint8_t *buffer = playback.buffer[index&1];
    if (remaining) {
        if (!playback.voiceRead) audioStopOwner(buffer);
        unsigned read = remaining < ReadBudget ? remaining : ReadBudget;
        if (fread(buffer+playback.voiceRead, 1, read, playback.speech) != read) return false;
        playback.voiceRead += read;
        if (playback.voiceRead == 2*bytes) DC_FlushRange(buffer, 2*bytes);
    }
    // Prefetch even while waiting for confirmation of the opening prompt.
    if (playback.scene->prompts && !playback.cueStart) return true;
    if (playback.age < playback.voiceAt[index]) return true;
    if (playback.voiceRead != 2*bytes) return false;
    for (unsigned i = 0; i < 2; i++) {
        audioStop(playback.channels[i]);
        playback.channels[i] = audioPlayPriority(AudioDialogue, buffer, buffer+i*bytes,
                                                  bytes, 37800, 84, 127*i, false, 0);
    }
    playback.nextVoice++;
    playback.voiceRead = 0;
    return true;
}

unsigned cinematicPressed(void) { return playback.pressed; }

SceneStep cinematicTick(unsigned pressed)
{
    const Cinematic *scene = playback.scene;
    if (!scene) return SceneHeld;
    if (!playback.age && scene->prepare) {
        playback.waitingForStep = false;
        if (!scene->prepare()) return playback.waitingForStep ? SceneHeld : SceneChanged;
    }
    playback.pressed = pressed;
    if (!playback.holdClock) playback.age++;
    playback.holdClock = false;
    unsigned age = playback.age;
    bool skipped = pressed && age >= scene->skipFrom && age < scene->skipUntil;
    if (skipped || (scene->complete ? scene->complete() : age >= scene->duration)) {
        if (scene->border && !scene->holdBorder) cinematicBorderEnd();
        releaseScene();
        if (scene->finish) scene->finish(skipped);
        return SceneFinished;
    }
    if (!advanceVoice()) {
        cinematicCancel();
        return SceneError;
    }
    if (age <= scene->reveal) setBrightness(1, -(int)(16*(scene->reveal-age)/scene->reveal));
    if (scene->cues && playback.page >= scene->prompts)
        while (playback.page < scene->count &&
               age-playback.cueStart >= scene->cues[playback.page-scene->prompts].end) playback.page++;
    return !scene->advance || scene->advance(age) ? SceneChanged : SceneHeld;
}

// Clear bitmap VRAM once per page and append only newly visible letters.
// The field may advance several ticks between two draws.
void captionDraw(Caption *caption, int bg, const Glyph *page, const uint16_t *palette, unsigned count)
{
    if (!page) {
        if (caption->page) bgHide(bg);
        *caption = (Caption){0};
        return;
    }
    if (page != caption->page || count < caption->drawn) {
        *caption = (Caption){.page = page};
        dmaFillHalfWords(0, bgGetGfxPtr(bg), 256*192);
        for (unsigned ink = 0; ink < 3; ink++)
            for (unsigned i = 1; i < 16; i++)
                BG_PALETTE[16*ink+i] = glyphColor(palette[i], ink);
        bgShow(bg);
    }
    if (count > caption->drawn) {
        glyphsDraw(bgGetGfxPtr(bg), page+caption->drawn, count-caption->drawn);
        caption->drawn = count;
    }
}

void cinematicDraw(int bg)
{
    const Cinematic *scene = playback.scene;
    unsigned i = playback.page;
    unsigned begin = playback.pageAt;
    if (scene->cues && i >= scene->prompts && i < scene->count)
        begin = playback.cueStart+scene->cues[i-scene->prompts].begin;
    const Glyph *text = NULL;
    const uint16_t *palette = NULL;
    unsigned count = 0;
    if (i < scene->count && playback.age >= begin) {
        const Page *page = &playback.pages[i];
        text = playback.letters+page->first;
        palette = page->palette;
        count = playback.showFull ? page->count : glyphsVisible(text, page->count, playback.age-begin);
    }
    if (scene->picture) scene->picture(bg, text, palette, count);
    else {
        captionDraw(&playback.caption, bg, text, palette, count);
        if (!text && scene->draw) scene->draw(bg);
    }
}

void cinematicPosition(const SceneWaypoint *path, unsigned count, int age, int *x, int *z)
{
    while (count > 1 && age >= path[1].at) { path++; count--; }
    *x = path->x;
    *z = path->z;
    if (count > 1 && age > path->at) {
        int elapsed = age-path->at, duration = path[1].at-path->at;
        *x += (path[1].x-path->x)*elapsed/duration;
        *z += (path[1].z-path->z)*elapsed/duration;
    }
}

unsigned cinematicFrame(const SceneClip *clips, unsigned count, unsigned age, unsigned *next)
{
    const SceneClip *clip = clips;
    while (count > 1 && age >= clip[1].at) { clip++; count--; }
    unsigned length = (clip->last-clip->first+1)*4096;
    unsigned offset = age < clip->at ? 0 : (age-clip->at)*clip->rate;
    if (clip->loop) offset %= length;
    else if (offset > length-4096) offset = length-4096;
    unsigned frame = clip->first*4096 + offset;
    if (next) *next = frame/4096 < clip->last ? frame/4096+1 : clip->loop ? clip->first : clip->last;
    return frame;
}

// Dms_KeyframeInterpGet extrapolates from the last two keys of an
// outgoing segment. It never blends into the next camera shot.
SceneKeys cinematicKeys(const SceneCut *cuts, unsigned count, unsigned age)
{
    const SceneCut *cut = cuts;
    while (count > 1 && age >= cut[1].at) { cut++; count--; }
    if (cut->first == cut->last) return (SceneKeys){cut->first, cut->first, 0};
    unsigned time = cut->first*4096;
    if (age > cut->at) time += (age-cut->at)*cut->rate;
    if (cut->holdQ12 && time > cut->holdQ12) time = cut->holdQ12;
    if (time > cut->last*4096u) time = cut->last*4096u;
    unsigned first = time >> 12;
    if (first == cut->last) first--;
    return (SceneKeys){first, first+1, time-first*4096};
}

SceneActor cinematicActor(SceneActor a, SceneActor b, int fraction)
{
    int turn = ((b.yaw-a.yaw+2048)&4095)-2048;
    return (SceneActor){cinematicLerp(a.x,b.x,fraction), cinematicLerp(a.y,b.y,fraction),
                        cinematicLerp(a.z,b.z,fraction), cinematicLerp(a.yaw,a.yaw+turn,fraction)&4095};
}
