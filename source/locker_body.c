// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S03 event 13 and LockerDeadBody_Update.
// Copyright (C) 2026 shdecompilations
#include "cinematic.h"
#include "vram_layout.h"
#include <nds.h>
#include "audio.h"
#include <stdlib.h>
#include <string.h>
#include "locker_body.h"

enum {
    PoseCount = 17, Vertices = 152, MaxCorners = 1024, Batches = 4,
    TextureBytes = 256*128/2, TextureOffset = TextureBankBytes+SharedActorTextureOffset,
    DoorOpenAge = 3, BodyImpactAge = 45, SceneEnd = 360
};

typedef struct { int16_t x, y, z; } PoseVertex;
typedef struct { uint16_t index; uint8_t u, v; } Corner;
typedef struct { uint8_t row, sides; uint16_t count; } Batch;
typedef struct {
    uint32_t offset, bytes;
    uint16_t rate;
    uint8_t volume, pan;
} BodyTone;
_Static_assert(sizeof(PoseVertex) == 6 && sizeof(Corner) == 4 && sizeof(BodyTone) == 12,
               "locker body data layout");

static PoseVertex poses[PoseCount][Vertices];
static Corner corners[MaxCorners];
static Batch batches[Batches];
static BodyTone tones[3];
static uint8_t *samples;
static unsigned bodyAge;
static int doorAngle, doorStep, soundChannel = -1;
static const CameraPose bodyCloseup = {-245473, 0, 82657, -258007, -9379, 87531};

bool lockerBodyLoad(FILE *file)
{
    static uint32_t texture[TextureBytes/4];
    uint16_t counts[2], palettes[32];
    uint32_t bytes;
    if (fread(counts, sizeof counts, 1, file) != 1 || counts[0] != Vertices || counts[1] != Batches ||
        fread(&bytes, sizeof bytes, 1, file) != 1 || !bytes || bytes > 96*1024 ||
        fread(texture, sizeof texture, 1, file) != 1 || fread(palettes, sizeof palettes, 1, file) != 1 ||
        fread(poses, sizeof poses, 1, file) != 1)
        return false;

    unsigned next = 0;
    for (unsigned i = 0; i < Batches; i++) {
        Batch *b = &batches[i];
        if (fread(b, sizeof *b, 1, file) != 1 || b->row >= 2 ||
            (b->sides != 3 && b->sides != 4) || !b->count || b->count % b->sides ||
            b->count > MaxCorners-next || fread(corners+next, sizeof(Corner), b->count, file) != b->count)
            return false;
        next += b->count;
    }
    for (unsigned i = 0; i < next; i++)
        if (corners[i].index >= Vertices || corners[i].v >= 128)
            return false;

    if (fread(tones, sizeof tones, 1, file) != 1) return false;
    for (unsigned i = 0; i < 3; i++) {
        const BodyTone *tone = &tones[i];
        if (!tone->rate || !tone->bytes || tone->volume > 127 || tone->pan > 127 ||
            ((tone->offset | tone->bytes) & 3) || tone->offset > bytes || tone->bytes > bytes-tone->offset)
            return false;
    }
    uint8_t *buffer = malloc(bytes);
    if (!buffer || fread(buffer, 1, bytes, file) != bytes) {
        free(buffer);
        return false;
    }
    if (!uploadTextureBankD(SharedActorTextureOffset, texture, sizeof texture,
                            ActorFirstPalette, palettes, sizeof palettes)) {
        free(buffer);
        return false;
    }
    lockerBodyUnload();
    samples = buffer;
    DC_FlushRange(samples, bytes);
    return true;
}

void lockerBodyUnload(void)
{
    if (soundChannel >= 0) audioStop(soundChannel);
    soundChannel = -1;
    audioFree(samples);
    samples = NULL;
    bodyAge = 0;
}

bool lockerBodyStart(void)
{
    unsigned flags = lockerFlags();
    if (!samples || (flags & (CatLockerOpened | LockerBodyFell)) != CatLockerOpened ||
        !playerInLockerBodyTrigger()) return false;
    bodyAge = 1;
    doorAngle = 0;
    doorStep = -128;
    cinematicBorderStart(BorderTrackFade);
    playerBeginLockerFall();
    return true;
}

bool lockerBodyActive(void) { return bodyAge != 0; }

static void playBodySound(unsigned i)
{
    if (soundChannel >= 0) audioStop(soundChannel);
    const BodyTone *tone = &tones[i];
    soundChannel = audioPlayOwned(samples, samples+tone->offset, tone->bytes, tone->rate,
                                  tone->volume, tone->pan, false, 0);
}

bool lockerBodyTick(void)
{
    unsigned age = ++bodyAge;
    if (age == DoorOpenAge) playBodySound(0);
    if (age >= DoorOpenAge && (age & 1)) {
        enum { FullyOpen = -1920, Rebound = -1791 };
        doorAngle += doorStep;
        if (doorStep == -128 && doorAngle <= FullyOpen) {
            doorAngle = FullyOpen;
            doorStep = 32;
            playBodySound(1);
        } else if ((doorStep < 0 && doorAngle < FullyOpen) || (doorStep > 0 && doorAngle >= Rebound)) {
            doorStep = -doorStep >> 1;
            if (abs(doorStep) == 1) doorStep = 0;
        }
    }
    if (age == BodyImpactAge) playBodySound(2);
    if (age == SceneEnd) {
        lockerSetFlags(LockerBodyFell);
        if (soundChannel >= 0) audioStop(soundChannel);
        soundChannel = -1;
        bodyAge = 0;
        cinematicBorderEnd();
        playerFinishLockerCamera(bodyCloseup);
        return true;
    }
    return (age & 1) != 0;
}

int lockerBodyDoorAngle(void)
{
    if (lockerBodyActive()) return doorAngle;
    return lockerFlags() & LockerBodyFell ? -1790 : 0;
}

bool lockerBodyView(CameraPose *view)
{
    if (!lockerBodyActive()) return false;
    *view = bodyCloseup;
    return true;
}

void lockerBodyDraw(unsigned fog, const Flashlight *lamp)
{
    if (!samples || (!lockerBodyActive() && !(lockerFlags() & LockerBodyFell))) return;
    // DEAD.ANM clip 1 advances at 20 keyframes per second and holds at 16.
    unsigned time = bodyAge ? bodyAge-1 : 3*(PoseCount-1);
    if (time > 3*(PoseCount-1)) time = 3*(PoseCount-1);
    unsigned frame = time/3, mix = time%3;
    const PoseVertex *a = poses[frame], *b = poses[frame+(mix != 0)];
    static struct { uint32_t xy; int32_t z; } submitted[Vertices];
    int sumX = 0, sumY = 0, sumZ = 0;
    for (unsigned i = 0; i < Vertices; i++) {
        int x = a[i].x+(b[i].x-a[i].x)*(int)mix/3;
        int y = a[i].y+(b[i].y-a[i].y)*(int)mix/3;
        int z = a[i].z+(b[i].z-a[i].z)*(int)mix/3;
        sumX += x;
        sumY -= y;
        sumZ -= z;
        submitted[i].xy = (uint16_t)x | (uint32_t)(uint16_t)y << 16;
        submitted[i].z = z;
    }
    glColor(lightingActorColor(lamp, sumX/(8*Vertices), sumY/(8*Vertices), sumZ/(8*Vertices), 1024));
    GFX_TEX_FORMAT = (TextureOffset >> 3) | (TEXTURE_SIZE_256 << 20) |
                     (TEXTURE_SIZE_128 << 23) | (GL_RGB16 << 26);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    const Corner *c = corners;
    for (unsigned i = 0; i < Batches; i++) {
        const Batch *batch = &batches[i];
        GFX_PAL_FORMAT = 2*(ActorFirstPalette+batch->row);
        glBegin(batch->sides == 3 ? GL_TRIANGLES : GL_QUADS);
        for (unsigned j = 0; j < batch->count; j++, c++) {
            glTexCoord2t16(c->u << 4, c->v << 4);
            GFX_VERTEX16 = submitted[c->index].xy;
            GFX_VERTEX16 = submitted[c->index].z;
        }
        glEnd();
    }
}
