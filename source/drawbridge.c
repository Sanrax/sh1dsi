// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 events 21, 22 and 29. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include "audio.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "drawbridge.h"
#include "game_state.h"
#include "glyph.h"

enum { Keyhole, SwitchQuestion, LoweredNotice, MessageCount };
enum { KeyTurn, SwitchPress, SpanStop, ToneCount };
enum { Hum, Motor, LoopCount };
enum { Raised = -568, SpinUp = 120, SwitchDelay = 30 };

typedef struct {
    uint16_t count, length, palette[16];
    Glyph glyphs[64];
} Message;
typedef struct {
    uint32_t offset, bytes;
    uint16_t rate;
    uint8_t volume, pan;
} Tone;
typedef struct {
    uint32_t bytes;
    uint16_t repeat, rate;
    uint8_t volume, padding[3];
} Loop;
_Static_assert(sizeof(Tone) == 12 && sizeof(Loop) == 12, "drawbridge sound layout");

static Message messages[MessageCount];
static Tone tones[ToneCount];
static Loop loops[LoopCount];
static uint8_t effects[64*1024] __attribute__((aligned(4)));
static uint8_t *loopsPcm[LoopCount];
static int playing[LoopCount] = {-1, -1};
static enum { Free, Notice, StartingMotor, Ask, PressedSwitch, Lowering } panelPhase;
static unsigned stateFlags, ticks, shown, selected, message;
static unsigned oldShown, oldSelection;
static int spanAngle = Raised;
static bool fastFade, panelLoaded;

static void stopChannel(int *channel)
{
    if (*channel >= 0) audioStop(*channel);
    *channel = -1;
}

void drawbridgeUnload(void)
{
    audioStopOwner(effects);
    for (unsigned i = 0; i < LoopCount; i++) {
        stopChannel(&playing[i]);
        audioFree(loopsPcm[i]);
        loopsPcm[i] = NULL;
    }
    panelLoaded = false;
    panelPhase = Free;
    spanAngle = drawbridgeLowered() ? 0 : Raised;
}

static bool loadPanel(FILE *file)
{
    struct { char magic[4]; uint32_t bytes; } h;
    if (fread(&h, sizeof h, 1, file) != 1 || memcmp(h.magic, "SHDP", 4) ||
        !h.bytes || h.bytes > 64*1024 || (h.bytes & 3)) return false;
    for (unsigned i = 0; i < MessageCount; i++) {
        Message *m = &messages[i];
        if (fread(m, offsetof(Message, glyphs), 1, file) != 1 || !m->count ||
            m->count > sizeof m->glyphs/sizeof m->glyphs[0] || !m->length || m->length > m->count ||
            (i == SwitchQuestion ? m->length == m->count : m->length != m->count) ||
            !glyphsRead(file, m->glyphs, m->count)) return false;
    }
    if (fread(tones, sizeof tones, 1, file) != 1) return false;
    for (unsigned i = 0; i < ToneCount; i++) {
        const Tone *t = &tones[i];
        if (!t->rate || !t->bytes || ((t->offset | t->bytes) & 3) || t->volume > 127 ||
            t->pan > 127 || t->offset > h.bytes || t->bytes > h.bytes-t->offset) return false;
    }
    audioStopOwner(effects);
    if (fread(effects, h.bytes, 1, file) != 1) return false;
    DC_FlushRange(effects, h.bytes);
    for (unsigned i = 0; i < LoopCount; i++) {
        Loop *loop = &loops[i];
        if (fread(loop, sizeof *loop, 1, file) != 1 || !loop->rate || !loop->repeat ||
            loop->bytes > 64*1024 || (loop->bytes & 3) || (loop->repeat & 1) ||
            loop->volume > 127 || 2u*loop->repeat >= loop->bytes) return false;
        loopsPcm[i] = malloc(loop->bytes);
        if (!loopsPcm[i] || fread(loopsPcm[i], loop->bytes, 1, file) != 1) return false;
        DC_FlushRange(loopsPcm[i], loop->bytes);
    }
    return fgetc(file) == EOF && !ferror(file);
}

static void sound(unsigned id)
{
    const Tone *t = &tones[id];
    audioPlayOwned(effects, effects+t->offset, t->bytes, t->rate, t->volume, t->pan, false, 0);
}

static void startLoop(unsigned id, unsigned volume)
{
    const Loop *loop = &loops[id];
    stopChannel(&playing[id]);
    playing[id] = audioPlayOwned(loopsPcm[id], loopsPcm[id], loop->bytes-2*loop->repeat,
                                  loop->rate, volume, 64, true, loop->repeat);
}

bool drawbridgeLoad(FILE *file)
{
    drawbridgeUnload();
    if (!loadPanel(file)) {
        drawbridgeUnload();
        return false;
    }
    if (stateFlags & DrawbridgePowered) startLoop(Hum, loops[Hum].volume*3/4);
    panelLoaded = true;
    return true;
}

unsigned drawbridgeFlags(void) { return stateFlags; }
bool drawbridgeLowered(void) { return (stateFlags & DrawbridgeLowered) != 0; }
int drawbridgeAngle(void) { return spanAngle; }
bool drawbridgeActive(void) { return panelPhase != Free; }

void drawbridgeRestore(unsigned flags)
{
    drawbridgeUnload();
    stateFlags = flags & DrawbridgeFlags;
    spanAngle = drawbridgeLowered() ? 0 : Raised;
}

bool drawbridgeStart(bool useKey)
{
    if (!panelLoaded || panelPhase != Free) return false;
    bool powered = (stateFlags & DrawbridgePowered) != 0;
    if (useKey && (powered || !inventoryAmount(ItemDrawbridgeKey))) return false;
    fastFade = useKey;
    selected = shown = ticks = oldShown = 0;
    oldSelection = 2;
    if (useKey) {
        stateFlags |= DrawbridgePowered;
        sound(KeyTurn);
        startLoop(Hum, 0);
        panelPhase = StartingMotor;
    } else {
        panelPhase = drawbridgeLowered() || !powered ? Notice : Ask;
        message = drawbridgeLowered() ? LoweredNotice : powered ? SwitchQuestion : Keyhole;
    }
    return true;
}

void drawbridgeTick(unsigned pressed)
{
    ++ticks;
    if (panelPhase == StartingMotor) {
        if (playing[Hum] >= 0) audioSetVolume(playing[Hum], loops[Hum].volume*ticks/240);
        if (ticks == SpinUp) {
            panelPhase = Ask;
            message = SwitchQuestion;
            ticks = 0;
        }
    } else if (panelPhase == Notice || panelPhase == Ask) {
        const Message *m = &messages[message];
        if (shown < m->length) {
            shown = pressed & (KEY_A | KEY_B) ? m->length : shown+1;
            if (shown == m->length) shown = m->count;
        } else if (panelPhase == Ask && (pressed & KEY_A) && !(pressed & KEY_B) && !selected) {
            sound(SwitchPress);
            panelPhase = PressedSwitch;
            ticks = 0;
        } else if (pressed & (KEY_A | KEY_B)) panelPhase = Free;
        else if (pressed & KEY_UP) selected = 0;
        else if (pressed & KEY_DOWN) selected = 1;
    } else if (panelPhase == PressedSwitch && ticks == SwitchDelay) {
        panelPhase = Lowering;
        ticks = 0;
        startLoop(Motor, loops[Motor].volume);
    } else if (panelPhase == Lowering) {
        // -49.94 degrees to level at 0.1 turn / 3 seconds.
        spanAngle = Raised + (int)(ticks*136/60);
        unsigned volume = (fastFade ? 15u : 60u);
        unsigned fade = ticks < volume ? volume-ticks : 0;
        if (playing[Motor] >= 0) audioSetVolume(playing[Motor], loops[Motor].volume*fade/volume);
        if (spanAngle >= 0) {
            spanAngle = 0;
            stateFlags |= DrawbridgeLowered;
            stopChannel(&playing[Motor]);
            sound(SpanStop);
            panelPhase = Free;
        }
    }
}

void drawbridgeDrawPrompt(int bg)
{
    if ((panelPhase != Notice && panelPhase != Ask) || !shown) {
        bgHide(bg);
        oldShown = 0;
        return;
    }
    const Message *m = &messages[message];
    bool first = !oldShown;
    if (shown != oldShown) {
        uint16_t *pixels = bgGetGfxPtr(bg);
        if (first) dmaFillHalfWords(0, pixels, 256*192);
        glyphsDraw(pixels, m->glyphs+oldShown, shown-oldShown);
        oldShown = shown;
    }
    unsigned highlighted = panelPhase == Ask && ticks/15%2 == 0 ? selected : 2;
    if (highlighted != oldSelection || first) {
        for (unsigned i = 1; i < 16; i++) {
            uint16_t white = m->palette[i]&0x7fff, red = white&31;
            BG_PALETTE[i] = white;
            BG_PALETTE[32+i] = highlighted == 0 ? red : white;
            BG_PALETTE[48+i] = highlighted == 1 ? red : white;
        }
        oldSelection = highlighted;
    }
    bgShow(bg);
}
