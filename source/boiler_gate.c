// SPDX-License-Identifier: GPL-3.0-only
// Adapted from MAP1_S02 event 18 and Map_WorldObjectsUpdate.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include "game_state.h"
#include "audio.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "boiler_gate.h"
#include "glyph.h"

typedef struct {
    uint32_t offset, bytes;
    uint16_t rate;
    uint8_t volume, pan;
} GateTone;
_Static_assert(sizeof(GateTone) == 12, "boiler tone layout");

typedef struct {
    uint16_t count, length, palette[16];
    Glyph glyphs[24];
} GateOption;

enum { GateLeft, GateRight, GateStop, GateOptions };
static enum { GateIdle, GateMenu, GateLook, GatePause, GateTurn } gatePhase;
static GateOption options[GateOptions];
static GateTone tones[2];
static uint8_t *samples;
static unsigned selected, majorLeaf, age, viewAge, speed, moved[2], angles[2], repeat;
static unsigned drawnSelection = GateOptions;
static int motorChannel = -1;
static bool watching;

bool boilerGateLoad(FILE *file)
{
    struct { char magic[4]; uint32_t bytes; uint16_t repeat, reserved; } header;
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHBG", 4) ||
        !header.bytes || header.bytes > 64*1024 || header.reserved || (header.repeat & 1))
        return false;
    for (unsigned i = 0; i < GateOptions; i++) {
        GateOption *option = &options[i];
        if (fread(option, offsetof(GateOption, glyphs), 1, file) != 1 || !option->count ||
            option->count > sizeof option->glyphs/sizeof option->glyphs[0] ||
            option->length != option->count || !glyphsRead(file, option->glyphs, option->count))
            return false;
    }
    if (fread(tones, sizeof tones, 1, file) != 1 || 2u*header.repeat >= tones[1].bytes)
        return false;
    for (unsigned i = 0; i < 2; i++) {
        const GateTone *tone = &tones[i];
        if (!tone->rate || !tone->bytes || ((tone->offset | tone->bytes) & 3) ||
            tone->offset > header.bytes || tone->bytes > header.bytes-tone->offset ||
            tone->volume > 127 || tone->pan > 127)
            return false;
    }
    uint8_t *buffer = malloc(header.bytes);
    if (!buffer || fread(buffer, 1, header.bytes, file) != header.bytes) {
        free(buffer);
        return false;
    }
    boilerGateUnload();
    samples = buffer;
    repeat = header.repeat;
    angles[0] = boilerGateOpened() ? 2048 : 1024;
    angles[1] = 2048;
    DC_FlushRange(samples, header.bytes);
    return true;
}

void boilerGateUnload(void)
{
    if (motorChannel >= 0) audioStop(motorChannel);
    motorChannel = -1;
    audioFree(samples);
    samples = NULL;
    gatePhase = GateIdle;
    watching = false;
}

bool boilerGateOpened(void) { return activeGame.schoolFlags & BasementGateOpen; }
unsigned boilerGateAngle(unsigned leaf) { return angles[leaf]; }
bool boilerGateActive(void) { return gatePhase != GateIdle; }

bool boilerGateStart(unsigned valve)
{
    if (!samples || !valve || valve > 2 || boilerGateActive()) return false;
    majorLeaf = valve-1;
    selected = age = 0;
    drawnSelection = GateOptions;
    gatePhase = GateMenu;
    return true;
}

static void gateSound(bool turning)
{
    const GateTone *tone = &tones[turning];
    int ch = audioPlayOwned(samples, samples+tone->offset, tone->bytes-(turning ? 2*repeat : 0), tone->rate,
                             turning ? 0 : tone->volume, tone->pan, turning, turning ? repeat : 0);
    if (turning) motorChannel = ch;
}

static void turnGate(void)
{
    // The original accelerates for the first quarter turn. Its second
    // leaf moves at half speed, including the signed rounding on left turns.
    enum { Delta = 204, MaxSpeed = 682, Accel = Delta*MaxSpeed/4096 };
    bool left = selected == GateLeft;
    speed = moved[0] < 1024 ? speed+Accel : speed > 170+Accel ? speed-Accel : 170;
    unsigned step = Delta*(speed < MaxSpeed ? speed : MaxSpeed)/4096;
    unsigned half = (step+left)/2;
    if (step > 2048-moved[0]) step = 2048-moved[0];
    if (half > 1024-moved[1]) half = 1024-moved[1];
    moved[0] += step;
    moved[1] += half;
    angles[majorLeaf] = (angles[majorLeaf]+(left ? 4096-step : step)) & 4095;
    angles[majorLeaf^1] = (angles[majorLeaf^1]+(left ? 4096-half : half)) & 4095;
    if (motorChannel >= 0) audioSetVolume(motorChannel, (speed/8)*tones[1].volume/127);
    if (moved[0] == 2048 && moved[1] == 1024) {
        if (motorChannel >= 0) audioStop(motorChannel);
        motorChannel = -1;
        if (angles[0] == 2048 && angles[1] == 2048) activeGame.schoolFlags |= BasementGateOpen;
        else activeGame.schoolFlags &= ~BasementGateOpen;
        gatePhase = GateMenu;
        selected = age = 0;
    }
}

bool boilerGateTick(unsigned pressed)
{
    // Event 18 moves the eye while the selected road still controls aim.
    static const CameraVector target = {249856, -4915, -245760};
    static const CameraMoveParams movement = {10240, 3072, 6144, 2048};
    bool cameraMoved = watching && ++viewAge % 3 == 0 &&
                       playerAdvanceSceneEye(target, &movement, 4096/20);
    ++age;
    if (gatePhase == GateMenu) {
        if ((pressed & KEY_UP) && selected) { --selected; age = 0; }
        if ((pressed & KEY_DOWN) && selected < GateStop) { ++selected; age = 0; }
        if ((pressed & KEY_B) || ((pressed & KEY_A) && selected == GateStop)) {
            gatePhase = GateIdle;
            watching = false;
            return true;
        }
        if (pressed & KEY_A) {
            bool first = !watching;
            watching = true;
            if (first) viewAge = 0;
            gatePhase = first ? GateLook : GatePause;
            age = 0;
            if (!first) gateSound(false);
            return true;
        }
    } else if (gatePhase == GateLook && age == 123) {
        gateSound(false);
        gatePhase = GatePause;
        age = 0;
    } else if (gatePhase == GatePause && age == 63) {
        gateSound(true);
        moved[0] = moved[1] = speed = age = 0;
        gatePhase = GateTurn;
    } else if (gatePhase == GateTurn && age % 3 == 0) {
        turnGate();
        return true;
    }
    return cameraMoved;
}

void boilerGateDrawPrompt(int bg)
{
    if (gatePhase != GateMenu) {
        drawnSelection = GateOptions;
        bgHide(bg);
        return;
    }
    if (selected != drawnSelection) {
        uint16_t *pixels = bgGetGfxPtr(bg);
        dmaFillHalfWords(0, pixels, 256*192);
        for (unsigned i = 0; i < GateOptions; i++) {
            GateOption *option = &options[i];
            for (unsigned j = 0; j < option->count; j++) option->glyphs[j].ink = i == selected;
            glyphsDraw(pixels, option->glyphs, option->count);
        }
        drawnSelection = selected;
    }
    for (unsigned i = 1; i < 16; i++) {
        uint16_t white = options[0].palette[i] & 0x7fff;
        BG_PALETTE[i] = white;
        BG_PALETTE[16+i] = (age/15)%2 ? white : RGB15(white & 31, 0, 0);
    }
    bgShow(bg);
}
