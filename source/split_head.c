// SPDX-License-Identifier: GPL-3.0-only
// Initial states and frame ranges from MAP1_S05 SplitHead_Control and Anim_BonesUpdate.
// Copyright (C) 2026 shdecompilations
#include <math.h>
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "arena.h"
#include "collision.h"
#include "split_head.h"

enum {
    Bones = 25, FrameStride = 234, TextureBytes = 8192, FirstPalette = 79, ToneCount = 2,
    WheelX = 80688, WheelZ = -78240, WheelRadius = 8128,
    BossRadius = 6963, HarryRadius = 1228, ArenaRadius = 2304
};
enum { FootstepTone, LungeTone };
typedef struct { int8_t parent, rotation, translation, offset[3]; } Bone;
typedef struct { int16_t xyz[3]; uint16_t bone; } Vertex;
typedef struct { uint16_t vertex; uint8_t u, v; } Corner;
typedef struct { uint8_t palette, sides; uint16_t count; } Batch;
typedef struct { int16_t r[3][3]; int t[3]; } Matrix;
typedef struct { uint32_t offset, bytes; uint16_t rate; uint8_t volume, pan; } Tone;
typedef enum { Waiting, Circling, Approaching, Lunging, Pausing } BossState;
_Static_assert(sizeof(Bone) == 6 && sizeof(Vertex) == 8 && sizeof(Corner) == 4 &&
               sizeof(Batch) == 4 && sizeof(Tone) == 12, "Split Head asset layout");

static Bone bones[Bones];
static int8_t motion[50][FrameStride];
static Vertex vertices[224];
static Corner corners[1172];
static Batch batches[7];
static unsigned vertexCount, batchCount;
static Tone tones[ToneCount];
// Sound channels read from ARM9 memory even after a diagnostic room jump.
static uint8_t samples[70000] __attribute__((aligned(4)));
static BossState bossState;
static int bossX, bossZ, bossYaw, speed, heading, courseAge;
static int first, last, bossFrame, blendFrom, blend, pauseAge;
static bool detouring;

bool splitHeadLoad(const char *directory)
{
    char path[64];
    int size = snprintf(path, sizeof path, "%s/splithead.dat", directory);
    if (size < 0 || (size_t)size >= sizeof path) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    struct { char magic[4]; uint16_t vertices, batches; uint32_t corners, bytes; } h;
    bool valid = fread(&h, sizeof h, 1, file) == 1 && !memcmp(h.magic, "SHBH", 4) &&
                 h.vertices && h.vertices <= sizeof vertices/sizeof vertices[0] &&
                 h.batches && h.batches <= sizeof batches/sizeof batches[0] &&
                 h.corners && h.corners <= sizeof corners/sizeof corners[0] &&
                 h.bytes && h.bytes <= sizeof samples && !(h.bytes & 3) &&
                 fread(bones, sizeof bones, 1, file) == 1 && fread(motion, sizeof motion, 1, file) == 1 &&
                 fread(vertices, sizeof vertices[0], h.vertices, file) == h.vertices;
    for (unsigned i = 1; valid && i < Bones; i++) {
        const Bone *b = &bones[i];
        valid = b->parent >= 0 && b->parent < i && b->rotation >= 0 && b->rotation < 25 &&
                b->translation >= -1 && b->translation < 3;
    }
    for (unsigned i = 0; valid && i < h.vertices; i++) valid = vertices[i].bone < Bones;
    unsigned offset = 0;
    for (unsigned i = 0; valid && i < h.batches; i++) {
        Batch *b = &batches[i];
        valid = fread(b, sizeof *b, 1, file) == 1 && b->palette < 4 && (b->sides == 3 || b->sides == 4) &&
                b->count && !(b->count%b->sides) && b->count <= h.corners-offset &&
                fread(corners+offset, sizeof corners[0], b->count, file) == b->count;
        if (valid) offset += b->count;
    }
    valid = valid && offset == h.corners;
    for (unsigned i = 0; valid && i < offset; i++)
        valid = corners[i].vertex < h.vertices && corners[i].u < 128 && corners[i].v < 128;
    uint16_t palettes[4*16];
    uint8_t *texture = valid ? malloc(TextureBytes) : NULL;
    valid = texture && fread(palettes, sizeof palettes, 1, file) == 1 &&
            fread(texture, TextureBytes, 1, file) == 1 && fread(tones, sizeof tones, 1, file) == 1;
    for (unsigned i = 0; valid && i < ToneCount; i++) {
        const Tone *tone = &tones[i];
        valid = tone->bytes && tone->rate && tone->volume <= 127 && tone->pan <= 127 &&
                !((tone->offset|tone->bytes)&3) && tone->offset <= h.bytes && tone->bytes <= h.bytes-tone->offset;
    }
    valid = valid && fread(samples, h.bytes, 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (valid) {
        DC_FlushRange(samples, h.bytes);
        vramSetBankD(VRAM_D_LCD);
        vramSetBankE(VRAM_E_LCD);
        memcpy(VRAM_D, texture, TextureBytes);
        memcpy((uint16_t *)VRAM_E+16*FirstPalette, palettes, sizeof palettes);
        vramSetBankE(VRAM_E_TEX_PALETTE);
        vramSetBankD(VRAM_D_TEXTURE_SLOT1);
        vertexCount = h.vertices;
        batchCount = h.batches;
        bossX = 80773;
        bossZ = -53657;
        heading = bossYaw = 2048;
        bossState = Waiting;
        first = 162; last = 171; bossFrame = 162*4096;
        blend = speed = pauseAge = 0;
        courseAge = 2458;
        detouring = false;
    }
    free(texture);
    return valid;
}

static void sound(unsigned id)
{
    const Tone *t = &tones[id];
    soundPlaySample(samples+t->offset, SoundFormat_16Bit, t->bytes, t->rate, t->volume, t->pan, false, 0);
}

static int angleTo(int x, int z)
{
    return (int)(atan2f(x-bossX,z-bossZ)*(4096.0f/(2*3.141592653589793f))) & 4095;
}

static int angleDifference(int a, int b) { return ((a-b+2048)&4095)-2048; }

static bool wheelBlocks(int x, int z, int radius)
{
    int dx = (x-bossX)/16, dz = (z-bossZ)/16;
    int cx = (WheelX-bossX)/16, cz = (WheelZ-bossZ)/16;
    int along = cx*dx + cz*dz;
    int length = dx*dx+dz*dz;
    if (along <= 0 || along >= length) return false;
    int64_t cross = (int64_t)cx*dz-(int64_t)cz*dx;
    return cross*cross < (int64_t)length*radius*radius;
}

static void setClip(int start, int end)
{
    blendFrom = bossFrame >> 12;
    first = start;
    last = end;
    bossFrame = start*4096;
    blend = 4096;
}

static void chooseCourse(int x, int z, int toward)
{
    const int clearance = (WheelRadius+ArenaRadius+128)/16;
    detouring = wheelBlocks(x,z,clearance);
    if (!detouring) {
        heading = toward;
        return;
    }
    // Follow a tangent on this side of the wheel. Use the measured chest
    // clearance so the rest of the body can turn without going through it.
    int dx = (WheelX-bossX)/16, dz = (WheelZ-bossZ)/16;
    int ahead = dx*dx+dz*dz-clearance*clearance;
    int side = bossX > WheelX+512 ? -1 : 1;
    int tangent = ahead > 0 ? (int)(atan2f(clearance,sqrt32(ahead))*651.89865f) : 1024;
    heading = (angleTo(WheelX,WheelZ)+side*tangent)&4095;
}

static int follow(int value, int goal, int amount)
{
    int difference = goal-value;
    if (difference < -amount) difference = -amount;
    if (difference > amount) difference = amount;
    return value+difference;
}

void splitHeadTick(int x, int z, int dt)
{
    if (!vertexCount || arenaIntroActive()) return;
    int dx = (x-bossX)/16, dz = (z-bossZ)/16;
    int distance = sqrt32(dx*dx+dz*dz)*16;
    int toward = distance ? angleTo(x,z) : bossYaw;
    int facing = abs(angleDifference(toward,bossYaw));
    int rate = 6, turnRate = 341, accel = 3277, targetSpeed = 0;
    bool exposedPath = !wheelBlocks(x,z,WheelRadius/16);
    if (bossState == Waiting) {
        bossState = Circling;
        setClip(172,201);
    }
    if (bossState == Circling) {
        courseAge += dt;
        if (courseAge >= 2458) {
            chooseCourse(x,z,toward);
            courseAge = 0;
        }
        int courseError = abs(angleDifference(heading,bossYaw));
        targetSpeed = courseError < 683 ? 4915 : 0;
        if (!detouring && courseError <= 341 && distance <= 23552) targetSpeed = -4915;
        if (distance < 26214 && facing < 171 && exposedPath) bossState = Approaching;
    }
    if (bossState == Approaching) {
        heading = toward;
        accel = 16384;
        if (!exposedPath || facing > 1024) {
            bossState = Circling;
            courseAge = 2458;
        } else if (distance > 16384) targetSpeed = 9830;
        else {
            accel = 65536;
            // The closed lunge starts between authored strides.
            if (!blend && ((bossFrame >> 12) >= 199 || (bossFrame >> 12) <= 174)) {
                bossState = Lunging;
                setClip(41,50);
                sound(LungeTone);
            }
        }
    }
    if (bossState == Lunging) {
        rate = 12;
        turnRate = 171;
        heading = toward;
        if (!blend && bossFrame >= 50*4096) {
            bossState = Pausing;
            pauseAge = 0;
            setClip(162,171);
        }
    } else if (bossState == Pausing) {
        pauseAge += dt;
        if (pauseAge >= 4096) {
            bossState = Circling;
            courseAge = 2458;
            setClip(172,201);
        }
    }
    bossYaw = follow(bossYaw, bossYaw+angleDifference(heading,bossYaw), turnRate*dt >> 12)&4095;
    speed = follow(speed,targetSpeed,accel*dt >> 12);
    int step = (speed*dt) >> 12;
    collisionMoveActor(&bossX,&bossZ,(sinLerp(bossYaw*8)*step)>>12,(cosLerp(bossYaw*8)*step)>>12,0,ArenaRadius);
    if (first == 172) {
        rate = abs(speed)*93/(10*4096);
        if (bossState == Approaching && distance <= 16384) rate = 24;
        else if (bossState == Approaching && rate < 12) rate = 12;
        if (speed < 0) rate = -rate;
    }
    if (blend) {
        int rate = first == 172 ? 4 : first == 41 ? 18 : 8;
        blend = follow(blend,0,rate*dt);
    } else {
        int previous = bossFrame >> 12;
        bossFrame += rate*dt;
        if (first != 41) {
            int length = (last-first+1)*4096;
            if (bossFrame < first*4096) bossFrame += length;
            if (bossFrame >= (last+1)*4096) bossFrame -= length;
        } else if (bossFrame > last*4096) bossFrame = last*4096;
        int key = bossFrame >> 12;
        if (first == 172 && key != previous && (key == 172 || key == 187)) sound(FootstepTone);
    }
}

void splitHeadBumpPlayer(int *x, int *z)
{
    int dx = *x-bossX, dz = *z-bossZ;
    int radius = BossRadius+HarryRadius;
    if (!vertexCount || abs(dx) >= radius || abs(dz) >= radius) return;
    int distance = sqrt32(dx*dx+dz*dz);
    if (distance >= radius || !distance) return;
    int step = radius-distance;
    collisionMove(x,z,dx*step/distance,dz*step/distance,0);
}

static int dot(const int16_t row[3], const int16_t vector[3])
{
    return (row[0]*vector[0]+row[1]*vector[1]+row[2]*vector[2]) >> 12;
}

static const int8_t *sample(int key) { return motion[key >= 162 ? key-152 : key-41]; }

static void skeleton(Matrix world[Bones])
{
    int key = bossFrame >> 12;
    int next = key < last ? key+1 : first == 41 ? last : first;
    const int8_t *a = sample(blend ? blendFrom : key);
    const int8_t *b = sample(blend ? first : next);
    int mix = blend ? 4096-blend : bossFrame & 4095;
    world[0] = (Matrix){.r = {{4096,0,0}, {0,4096,0}, {0,0,4096}}};
    for (unsigned i = 1; i < Bones; i++) {
        const Bone *bone = &bones[i];
        const Matrix *parent = &world[(unsigned)bone->parent];
        int16_t columns[3][3], t[3];
        for (unsigned j = 0; j < 3; j++) {
            int pos = 3*bone->translation + (int)j;
            t[j] = bone->translation < 0 ? 4*bone->offset[j] : 4*a[pos]+((b[pos]-a[pos])*mix >> 10);
            for (unsigned k = 0; k < 3; k++) {
                int n = 9+9*bone->rotation+3*k+j;
                columns[j][k] = 32*a[n]+((b[n]-a[n])*mix >> 7);
            }
        }
        for (unsigned j = 0; j < 3; j++) {
            world[i].t[j] = parent->t[j]+dot(parent->r[j],t);
            for (unsigned k = 0; k < 3; k++) world[i].r[j][k] = dot(parent->r[j],columns[k]);
        }
    }
}

ARM_CODE void splitHeadDraw(unsigned color)
{
    if (!vertexCount) return;
    Matrix world[Bones];
    static int16_t positions[sizeof vertices/sizeof vertices[0]][3];
    skeleton(world);
    for (unsigned i = 0; i < vertexCount; i++) {
        const Vertex *v = &vertices[i];
        const Matrix *m = &world[v->bone];
        positions[i][0] = 8*(m->t[0]+dot(m->r[0],v->xyz));
        positions[i][1] = -8*(m->t[1]+dot(m->r[1],v->xyz));
        positions[i][2] = -8*(m->t[2]+dot(m->r[2],v->xyz));
    }
    RoomOrigin origin = roomOrigin();
    glPushMatrix();
    glTranslatef32((bossX-origin.x)/2,0,(origin.z-bossZ)/2);
    glRotateYi(-bossYaw*8);
    GFX_TEX_FORMAT = (128*1024 >> 3) | (TEXTURE_SIZE_128 << 20) | (TEXTURE_SIZE_128 << 23) |
                     (GL_RGB16 << 26);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT);
    glColor(color);
    const Corner *c = corners;
    for (unsigned i = 0; i < batchCount; i++) {
        const Batch *b = &batches[i];
        GFX_PAL_FORMAT = 2*(FirstPalette+b->palette);
        glBegin(b->sides == 3 ? GL_TRIANGLES : GL_QUADS);
        for (unsigned j = 0; j < b->count; j++, c++) {
            const int16_t *p = positions[c->vertex];
            glTexCoord2t16(c->u << 4,c->v << 4);
            glVertex3v16(p[0],p[1],p[2]);
        }
        glEnd();
    }
    glPopMatrix(1);
}
