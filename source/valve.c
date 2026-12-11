// SPDX-License-Identifier: GPL-3.0-only
// Adapted from MAP1_S03 event 8 and maps/common/particles/water.c.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "valve.h"
#include "glyph.h"

typedef struct {
    uint16_t count, length, palette[16];
    Glyph glyphs[64];
} ValveText;

static struct {
    uint16_t times[6];
    CameraPose views[5];
    ValveText prompt, wrongHole;
} *art;
static const CameraPose turnView = {-50708, -4915, -57630, -37847, -3112, -47636};
typedef enum { ValveIdle, ValveStopping, ValvePrompt, ValveLeadIn, ValveOpening,
               ValveFlow, ValveWrongHole, ValveClosing, ValveRestore } ValvePhase;
static ValvePhase phase;
static unsigned age, shown, choice, soundCount;
static int angle, handAngle, volume;
static int preSceneHeading;
static bool plugged, prompt, movedLast;

bool roofValveAvailable(void)
{
    unsigned flags = roofDrainFlags();
    return !(flags & RoofValveSign) || ((flags & RoofKeySeen) && !(flags & RoofKeyFlushed));
}

static bool readText(FILE *file, ValveText *text, bool choices)
{
    return fread(text, offsetof(ValveText, glyphs), 1, file) == 1 &&
           text->count > 0 && text->count <= sizeof text->glyphs/sizeof text->glyphs[0] &&
           text->length > 0 && text->length + (choices ? 5 : 0) == text->count &&
           glyphsRead(file, text->glyphs, text->count);
}

bool roofValveStart(const char *dir)
{
    char path[64], magic[4];
    snprintf(path, sizeof path, "%s/roofvalve.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    art = malloc(sizeof *art);
    bool ok = art && fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHV2", 4) &&
              fread(art->times, sizeof art->times, 1, file) == 1 &&
              fread(art->views, sizeof art->views, 1, file) == 1 && playerLoadValveAnimation(file);
    // The two shots share the first movement. The ball enables a third shot.
    static const uint16_t expected[] = {0, 4096, 16384, 22528, 40960, 49152};
    unsigned flags = roofDrainFlags();
    prompt = (flags & RoofKeySeen) && !(flags & RoofKeyFlushed);
    plugged = flags & RoofBallPlugged;
    ok = ok && !memcmp(art->times, expected, sizeof expected) &&
         readText(file, &art->prompt, false) &&
         (!prompt || (readText(file, &art->prompt, true) && readText(file, &art->wrongHole, false)));
    fclose(file);
    if (!ok) {
        free(art);
        art = NULL;
        return false;
    }
    roofDrainSetFlags(RoofValveSign);
    phase = ValveStopping;
    age = shown = choice = 0;
    return true;
}

bool roofValveActive(void) { return phase != ValveIdle; }
bool roofValveHidePlayer(void) { return phase == ValveFlow || phase == ValveWrongHole; }
int roofValveAngle(void) { return angle; }
unsigned roofValveVolume(void) { return volume; }

int roofValveBorder(void)
{
    if (phase < ValveLeadIn) return 6;
    if (phase == ValveLeadIn && age < 16) return 6 + (int)(13*age/16);
    if (phase == ValveRestore) return 19 - (int)(13*age/16);
    return 19;
}

void roofValveCancel(void)
{
    free(art);
    art = NULL;
    phase = ValveIdle;
    angle = volume = 0;
}

static const ValveText *displayText(void)
{
    if (phase == ValvePrompt) return &art->prompt;
    if (phase == ValveWrongHole) return &art->wrongHole;
    return NULL;
}

static bool dialogue(unsigned pressed, bool questions, bool *accept)
{
    const ValveText *text = displayText();
    unsigned final = text->length;
    if (questions && (pressed & (KEY_UP | KEY_DOWN))) choice ^= 1;
    if (shown < final) {
        if (pressed & (KEY_A | KEY_B)) shown = final;
        else shown += final-shown < 2 ? final-shown : 2;
        return false;
    }
    if (!(pressed & (KEY_A | KEY_B))) return false;
    *accept = questions && !choice && (pressed & KEY_A);
    return true;
}

static void valveMotion(bool closing, unsigned length, void (*sound)(ValveSound))
{
    enum { LastFrame = (ValveFrames-1)*4096, Blend = 6, Pause = 8 };
    unsigned position = age <= Pause ? 0 : LastFrame*(age-Pause)/(length-Pause);
    unsigned frame = closing ? position : LastFrame-position;
    playerValveFrame(frame, !closing && age < Blend ? 4096*(Blend-age)/Blend : 0);
    int hand = playerValveHandAngle();
    int movement = ((handAngle-hand+2048) & 4095)-2048;
    handAngle = hand;
    if (position < 6*4096 || position >= 37*4096) return;
    if (closing ? movement > 0 : movement < 0) {
        if (!movedLast && soundCount < 4) {
            sound(soundCount ? ValveClick : ValveCreak);
            if (soundCount == 1) sound(closing ? ValveStopWater : ValveStartWater);
            soundCount++;
        }
        angle += movement;
        if (!closing && soundCount > 1) {
            volume -= movement;
            if (volume > 4080) volume = 4080;
        }
        movedLast = true;
    } else {
        movedLast = false;
    }
}

bool roofValveTick(unsigned pressed, void (*sound)(ValveSound))
{
    bool accept;
    switch (phase) {
    case ValveIdle:
        return false;
    case ValveStopping:
        if (!playerStopped()) return playerTick(0, 0, PlayerMove);
        phase = ValvePrompt;
        return true;
    case ValvePrompt:
        age++;
        if (dialogue(pressed, prompt, &accept)) {
            if (!accept) roofValveCancel();
            else {
                preSceneHeading = playerRoadHeading();
                playerBeginValve();
                phase = ValveLeadIn;
                age = 0;
            }
        }
        return true;
    case ValveLeadIn:
        if (++age == 94) {
            phase = ValveOpening;
            age = 0;
            movedLast = false;
            soundCount = 0;
        }
        return playerTick(0, 0, PlayerMove) || age < 17;
    case ValveOpening:
        if (++age & 1) return false;
        valveMotion(false, 358, sound);
        if (age == 358) {
            phase = ValveFlow;
            age = 0;
        }
        return true;
    case ValveFlow:
        if (++age >= (plugged ? 724 : 332)) {
            age = shown = 0;
            phase = plugged ? ValveClosing : ValveWrongHole;
            if (plugged) roofDrainSetFlags(RoofKeyFlushed);
            movedLast = false;
            soundCount = 0;
        }
        return !(age & 1);
    case ValveWrongHole:
        age++;
        if (dialogue(pressed, false, &accept)) {
            phase = ValveClosing;
            age = 0;
        }
        return !(age & 1);
    case ValveClosing:
        if (++age & 1) return false;
        valveMotion(true, 350, sound);
        if (age == 350) {
            sound(ValveStopWater);
            playerResumeSceneCamera(turnView, preSceneHeading, 4096/30, 4096);
            phase = ValveRestore;
            age = 0;
            volume = 0;
        }
        return true;
    case ValveRestore:
        playerTick(0, 0, PlayerMove);
        if (++age == 16) roofValveCancel();
        return true;
    }
    return false;
}

static int mix(int a, int b, unsigned part, unsigned total)
{
    return a + (b-a)*(int)part/(int)total;
}

bool roofValveView(CameraPose *camera)
{
    if (phase < ValveLeadIn || phase == ValveRestore) return false;
    *camera = turnView;
    if (!roofValveHidePlayer()) return true;
    unsigned time = phase == ValveWrongHole ? art->times[3] : age*4096/60;
    unsigned index = plugged ? 2 : 0;
    unsigned stage = 1;
    while (stage < (plugged ? 5u : 3u) && time >= art->times[stage]) stage++;
    index += stage/2;
    const CameraPose *b = &art->views[index];
    *camera = *b;
    if (!(stage & 1)) {
        const CameraPose *a = b-1;
        unsigned part = time-art->times[stage-1], total = art->times[stage]-art->times[stage-1];
        *camera = (CameraPose){
            mix(a->x,b->x,part,total), mix(a->y,b->y,part,total), mix(a->z,b->z,part,total),
            mix(a->watchX,b->watchX,part,total), mix(a->watchY,b->watchY,part,total),
            mix(a->watchZ,b->watchZ,part,total)
        };
    }
    return true;
}

void roofValveDrawPrompt(int bg)
{
    static ValvePhase previous;
    static unsigned lastShown;
    const ValveText *text = displayText();
    if (!text || !shown) {
        bgHide(bg);
        previous = ValveIdle;
        lastShown = 0;
        return;
    }
    unsigned visible = shown == text->length ? text->count : shown;
    uint16_t *pixels = bgGetGfxPtr(bg);
    if (phase != previous || visible < lastShown) {
        dmaFillHalfWords(0, pixels, 256*192);
        lastShown = 0;
    }
    if (visible > lastShown) glyphsDraw(pixels, text->glyphs+lastShown, visible-lastShown);
    for (unsigned i = 1; i < 16; i++) {
        uint16_t white = text->palette[i] & 0x7fff;
        BG_PALETTE[i] = white;
        for (unsigned j = 0; j < 2; j++)
            BG_PALETTE[(2+j)*16+i] = j == choice && !(age/15%2) ? RGB15(white & 31, 0, 0) : white;
    }
    previous = phase;
    lastShown = visible;
    bgShow(bg);
}

static void dropVertex(RoomOrigin origin, int x, int y, int z, int u, int v)
{
    glTexCoord2t16(16*u, 16*v);
    glVertex3v16((x-origin.x)/2, -y/2, (origin.z-z)/2);
}

void roofValveDrawWater(unsigned texture, unsigned palette, unsigned fog)
{
    if (!roofValveHidePlayer()) return;
    // The stream falls from the outlet, follows the gutter, then passes
    // the blocked hole only if the ball is in place. MAP1_S03 uses a
    // 0.25 m trailing strip and 0.18 m half-width on the first two legs.
    static const struct { int x, y, z, endX, endY, endZ; unsigned speed; } path[] = {
        {-41779,-1433,-54681,-41779,410,-54681,102},
        {-41984,410,-53166,-41984,532,-73318,55},
        {-41369,532,-72704,-69304,655,-72704,55},
    };
    RoomOrigin origin = roomOrigin();
    unsigned legs = plugged ? 3 : 2, time = phase == ValveWrongHole ? age+332 : age;
    GFX_TEX_FORMAT = texture;
    GFX_PAL_FORMAT = palette;
    glColor(RGB15(31,31,31));
    for (unsigned leg = 0; leg < legs; leg++) {
        unsigned count = leg == 2 ? 60 : leg == 0 && plugged ? 45 : 40;
        int dx = leg == 2 ? 0 : 368, dz = leg == 2 ? 614 : 0;
        for (unsigned i = 0; i < count; i++) {
            unsigned progress = (i*2543 + leg*1597 + time*path[leg].speed) & 4095;
            unsigned start = progress > 232 ? progress-232 : 0;
            int x = mix(path[leg].x,path[leg].endX,progress,4096);
            int y = mix(path[leg].y,path[leg].endY,progress,4096);
            int z = mix(path[leg].z,path[leg].endZ,progress,4096);
            int tx = mix(path[leg].x,path[leg].endX,start,4096);
            int ty = mix(path[leg].y,path[leg].endY,start,4096);
            int tz = mix(path[leg].z,path[leg].endZ,start,4096);
            if (leg == 0) {
                int shift = (int)((i*397 & 511))-256;
                z += shift;
                tz += shift;
                dx = 230;
            }
            unsigned u = (i%3 == 0) ? 64 : 96, v = (i%3 == 2) ? 64 : 0;
            glPolyFmt(POLY_ALPHA(8) | POLY_CULL_NONE | POLY_ID(16+(i&15)) | fog);
            glBegin(GL_QUADS);
            dropVertex(origin,x+dx,y,z+dz,u,v);
            dropVertex(origin,x-dx,y,z-dz,u+31,v);
            dropVertex(origin,tx-dx,ty,tz-dz,u+31,v+63);
            dropVertex(origin,tx+dx,ty,tz+dz,u,v+63);
            glEnd();
        }
    }

    // MAP1_S03 uses 40 splashes at the outlet and plugged drain and 60 at the key.
    for (unsigned leg = 0; leg < legs; leg++) {
        int x = leg == 2 ? -69058 : leg == 1 ? -41984 : -41779;
        int z = leg == 2 ? -72704 : leg == 1 ? -72581 : -54681;
        int y = leg == 2 ? 819 : leg == 1 ? (plugged ? 901 : 819) : 492;
        for (unsigned i = 0; i < (leg == 2 ? 60u : 40u); i++) {
            unsigned life = leg == 0 ? 18 : 21, t = (time+23*i)%life;
            if (!t) continue;
            int s = sinLerp(8192*t/life), w = s*(leg == 0 ? 330 : 210)/4096;
            int px = x+((int)((i*703)&1023)-512)/2;
            int pz = z+((int)((i*389)&1023)-512)/2;
            unsigned v = (i&3)*32, alpha = 10*(t*2 < life ? t : life-t)*2/life+1;
            glPolyFmt(POLY_ALPHA(alpha) | POLY_CULL_NONE | POLY_ID(32+(i&15)) | fog);
            glBegin(GL_QUADS);
            dropVertex(origin,px-w,y-2*w,pz-w,0,v);
            dropVertex(origin,px+w,y-2*w,pz+w,63,v);
            dropVertex(origin,px+w,y,pz+w,63,v+31);
            dropVertex(origin,px-w,y,pz-w,0,v+31);
            glEnd();
        }
    }
}
