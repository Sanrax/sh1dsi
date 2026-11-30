// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S01 event 3 and CHRC.DMS playback. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "dahlia.h"
#include "glyph.h"

enum { Lines = 20, DmsFrames = 254, MotionFrames = 227,
       TextureBytes = 16*1024, FirstPalette = 79, SkinPalettes = 11,
       FlaurosMesh = 16, EmptyHandMesh = 32, VoiceBytesMax = 98*4032, FadeIn = 24,
       HarryApproach = 1704, HarryStops = 1932, DahliaReaches = 3033,
       DahliaSetsDown = 3729, DahliaTurns = 4116, DahliaLeaves = 4446,
       HarryCalls = 4497, SideDoorOpen = 4851, SideDoorClose = 4923, SceneEnd = 4983 };

typedef struct { int16_t x, y, z, yaw; } Actor;
typedef struct { int16_t camera[7]; Actor harry, dahlia; } SceneFrame;
typedef struct { int16_t xyz[3]; } Position;
typedef struct { uint16_t vertex; uint8_t u, v; } Corner;
typedef struct { uint8_t palette, sides; uint16_t count; } Batch;
_Static_assert(sizeof(SceneFrame) == 30 && sizeof(Position) == 6 &&
               sizeof(Corner) == 4 && sizeof(Batch) == 4, "Dahlia asset layout");

static const uint16_t cueStart[Lines] = {
    27, 198, 576, 744, 930, 1131, 1242, 1401, 1629, 1812,
    1986, 2262, 2457, 2757, 3064, 3340, 3594, 3879, 4116, 4497
};
static const uint16_t cueEnd[Lines] = {
    198, 576, 741, 930, 1131, 1242, 1401, 1626, 1809, 1932,
    2262, 2457, 2757, 3030, 3340, 3594, 3836, 4113, 4422, 4677
};
static struct { uint16_t palette[16]; Glyph letters[80]; unsigned count; } subtitle[Lines];
static SceneFrame sequence[DmsFrames];
static uint16_t vertexCount, batchCount;
static Position *poses;
static Batch batches[24];
static Corner corners[1700];

static FILE *speech;
static uint32_t voiceBytes[Lines], voiceRead;
static uint8_t *voiceBuffer[2];
static unsigned nextVoice;
static int channels[2] = {-1, -1};
static int age = -1, displayed = -1;
static SceneFrame pose;
static unsigned dahliaFrame, dahliaNext;
static bool holdsFlauros;

static void stopVoices(void)
{
    for (unsigned side = 0; side < 2; side++) {
        if (channels[side] >= 0) soundKill(channels[side]);
        channels[side] = -1;
    }
}

static void release(void)
{
    stopVoices();
    if (speech) fclose(speech);
    speech = NULL;
    free(voiceBuffer[0]);
    free(voiceBuffer[1]);
    voiceBuffer[0] = voiceBuffer[1] = NULL;
    free(poses);
    poses = NULL;
    age = -1;
}

static bool loadVoiceIndex(FILE *file)
{
    char magic[4];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHDV", 4) ||
        fread(voiceBytes, sizeof voiceBytes, 1, file) != 1) return false;
    unsigned end = sizeof magic + sizeof voiceBytes, capacity[2] = {0, 0};
    for (unsigned i = 0; i < Lines; i++) {
        unsigned bytes = voiceBytes[i];
        if (!bytes || bytes > VoiceBytesMax || (bytes & 3)) return false;
        end += 2*bytes;
        if (bytes > capacity[i&1]) capacity[i&1] = bytes;
    }
    if (fseek(file, 0, SEEK_END) || ftell(file) != end ||
        fseek(file, sizeof magic+sizeof voiceBytes, SEEK_SET)) return false;
    for (unsigned i = 0; i < 2; i++)
        voiceBuffer[i] = malloc(2*capacity[i]);
    return voiceBuffer[0] && voiceBuffer[1];
}

static bool loadScene(FILE *file)
{
    struct { char magic[4]; uint16_t vertices, batches; uint32_t corners; } header;
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHDC", 4) ||
        !header.vertices || header.vertices > 384 ||
        !header.batches || header.batches > sizeof batches/sizeof batches[0] ||
        !header.corners || header.corners > sizeof corners/sizeof corners[0] ||
        fread(sequence, sizeof sequence, 1, file) != 1 || !playerLoadChurchAnimation(file))
        return false;
    for (unsigned i = 0; i < DmsFrames; i++) {
        int projection = sequence[i].camera[6];
        if (projection < 128 || projection > 512) return false;
    }
    uint16_t palettes[SkinPalettes*16];
    uint8_t *texture = malloc(TextureBytes);
    bool ok = texture && fread(palettes, sizeof palettes, 1, file) == 1 &&
              fread(texture, TextureBytes, 1, file) == 1;
    if (ok) {
        vramSetBankD(VRAM_D_LCD);
        vramSetBankE(VRAM_E_LCD);
        memcpy((uint8_t *)VRAM_D+ChurchSkinOffset, texture, TextureBytes);
        memcpy((uint16_t *)VRAM_E+16*FirstPalette, palettes, sizeof palettes);
        vramSetBankD(VRAM_D_TEXTURE_SLOT1);
        vramSetBankE(VRAM_E_TEX_PALETTE);
    }
    free(texture);
    if (!ok) return false;

    unsigned count = header.vertices*MotionFrames;
    poses = malloc(count*sizeof *poses);
    if (!poses || fread(poses, sizeof *poses, count, file) != count) return false;
    unsigned total = 0;
    for (unsigned i = 0; i < header.batches; i++) {
        Batch *b = &batches[i];
        if (fread(b, sizeof *b, 1, file) != 1 || (b->palette & ~(FlaurosMesh|EmptyHandMesh)) >= SkinPalettes ||
            (b->sides != 3 && b->sides != 4) || !b->count || b->count%b->sides ||
            b->count > header.corners-total ||
            fread(corners+total, sizeof corners[0], b->count, file) != b->count) return false;
        total += b->count;
    }
    if (total != header.corners) return false;
    for (unsigned i = 0; i < total; i++)
        if (corners[i].vertex >= header.vertices || corners[i].v >= 128) return false;
    for (unsigned i = 0; i < Lines; i++) {
        uint16_t counts[2];
        if (fread(counts, sizeof counts, 1, file) != 1 || !counts[0] || counts[0] != counts[1] ||
            counts[0] > sizeof subtitle[i].letters/sizeof subtitle[i].letters[0] ||
            fread(subtitle[i].palette, sizeof subtitle[i].palette, 1, file) != 1 ||
            !glyphsRead(file, subtitle[i].letters, counts[0])) return false;
        subtitle[i].count = counts[0];
    }
    vertexCount = header.vertices;
    batchCount = header.batches;
    return fgetc(file) == EOF && !ferror(file);
}

static int minimum(int a, int b) { return a < b ? a : b; }

static int lerp(int a, int b, int fraction) { return a+(((b-a)*fraction) >> 12); }

static Actor actorLerp(const Actor *a, const Actor *b, int fraction)
{
    int twist = ((b->yaw-a->yaw+2048)&4095)-2048;
    return (Actor){lerp(a->x,b->x,fraction), lerp(a->y,b->y,fraction),
                   lerp(a->z,b->z,fraction), lerp(a->yaw,a->yaw+twist,fraction)&4095};
}

static void updatePose(void)
{
    int frame = 0;
    // DMS track rates and waits from func_800CED88. Cue and animation
    // boundaries are measured on the original NTSC-U event clock.
    if (age >= DahliaLeaves)
        frame = minimum(253*4096, 166*4096+(age-DahliaLeaves)*1023);
    else if (age >= DahliaTurns)
        frame = minimum(165*4096, 142*4096+(age-DahliaTurns)*682);
    else if (age >= DahliaReaches)
        frame = minimum(571624, 24*4096+(age-DahliaReaches)*680);
    else if (age >= HarryApproach)
        frame = minimum(81636, 4096+(age-HarryApproach)*340);
    unsigned first = frame >> 12, next = first+1;
    int fraction = frame&4095;
    // Dms_SegmentStateGet extrapolates the outgoing cut at its last
    // keyframe. Frame 0 is a one-frame segment.
    if (!first) next = first;
    if (first == 23 || first == 141 || first == 165 || first == 253) {
        next = first--;
        fraction += 4096;
    }
    const SceneFrame *a = &sequence[first], *b = &sequence[next];
    for (unsigned i = 0; i < 7; i++) pose.camera[i] = lerp(a->camera[i], b->camera[i], fraction);
    pose.harry = actorLerp(&a->harry, &b->harry, fraction);
    pose.dahlia = actorLerp(&a->dahlia, &b->dahlia, fraction);
    playerScriptedPose(16*pose.harry.x, 16*pose.harry.z, pose.harry.yaw);
    if (age < HarryApproach) playerChurchFrame(745, (age*136)%(4*4096));
    else if (age < HarryStops) playerChurchFrame(723, minimum(21*4096,(age-HarryApproach)*341));
    else if (age < HarryCalls) playerTick(0, 0, PlayerMove);
    else playerChurchFrame(678, minimum(44*4096,(age-HarryCalls)*1092));

    unsigned begin, end, rate, elapsed;
    bool loop = false;
    if (age >= DahliaLeaves) {
        begin = 16; end = 44; rate = 1024; elapsed = age-DahliaLeaves; loop = true;
    } else if (age >= DahliaTurns) {
        begin = 86; end = 109; rate = 286; elapsed = age-DahliaTurns;
    } else if (age >= DahliaSetsDown) {
        begin = 176; end = 226; rate = 478; elapsed = age-DahliaSetsDown;
    } else if (age >= DahliaReaches) {
        begin = 110; end = 175; rate = 478; elapsed = age-DahliaReaches;
    } else {
        begin = 0; end = 15; rate = 341; elapsed = age; loop = true;
    }
    unsigned length = (end-begin+1)*4096;
    unsigned offset = loop ? elapsed*rate%length : (unsigned)minimum(length-4096, elapsed*rate);
    dahliaFrame = begin*4096+offset;
    dahliaNext = (dahliaFrame >> 12) < end ? (dahliaFrame >> 12)+1 : loop ? begin : end;
    holdsFlauros = dahliaFrame >= 144*4096 && dahliaFrame < 198*4096;
}

bool dahliaStart(FILE *scene, FILE *voices)
{
    if (!loadScene(scene) || !loadVoiceIndex(voices)) {
        release();
        return false;
    }
    speech = voices;
    age = 0;
    displayed = -1;
    nextVoice = voiceRead = 0;
    playerStopMovement();
    bgHide(3);
    setBrightness(1, -16);
    updatePose();
    return true;
}

bool dahliaActive(void) { return age >= 0; }

static bool streamVoice(void)
{
    if (nextVoice >= Lines) return true;
    unsigned bytes = voiceBytes[nextVoice], remaining = 2*bytes-voiceRead;
    uint8_t *buffer = voiceBuffer[nextVoice&1];
    if (remaining) {
        unsigned block = minimum(remaining, 16*1024);
        if (fread(buffer+voiceRead, 1, block, speech) != block) return false;
        voiceRead += block;
    }
    if (age != cueStart[nextVoice]) return true;
    if (voiceRead != 2*bytes) return false;
    stopVoices();
    DC_FlushRange(buffer, 2*bytes);
    for (unsigned side = 0; side < 2; side++)
        channels[side] = soundPlaySample(buffer+side*bytes, SoundFormat_16Bit,
                                         bytes, 37800, 84, 127*side, false, 0);
    nextVoice++;
    voiceRead = 0;
    return true;
}

bool dahliaTick(bool skip, void (*doorSound)(bool closing))
{
    ++age;
    if (skip || age >= SceneEnd) {
        release();
        playerChurchFinish();
        return true;
    }
    if (!streamVoice()) return false;
    if (age <= FadeIn) setBrightness(1, -16*(FadeIn-age)/FadeIn);
    if (age == SideDoorOpen || age == SideDoorClose) doorSound(age == SideDoorClose);
    updatePose();
    return true;
}

CameraPose dahliaView(void)
{
    const int16_t *c = pose.camera;
    return (CameraPose){16*c[0],16*c[1],16*c[2],16*c[3],16*c[4],16*c[5]};
}

int dahliaProjection(void) { return pose.camera[6]; }
bool dahliaFlaurosPlaced(void) { return age >= 3900 && !holdsFlauros; }

ARM_CODE void dahliaDraw(unsigned fog, unsigned color)
{
    if (age >= SideDoorClose) return;
    static Position points[384];
    unsigned first = (dahliaFrame >> 12)*vertexCount;
    unsigned next = dahliaNext*vertexCount, mix = dahliaFrame&4095;
    for (unsigned i = 0; i < vertexCount; i++)
        for (unsigned axis = 0; axis < 3; axis++)
            points[i].xyz[axis] = lerp(poses[first+i].xyz[axis], poses[next+i].xyz[axis], mix);
    RoomOrigin origin = roomOrigin();
    glPushMatrix();
    glTranslatef32(8*pose.dahlia.x-origin.x/2, -8*pose.dahlia.y, origin.z/2-8*pose.dahlia.z);
    glRotateYi(-8*pose.dahlia.yaw);
    GFX_TEX_FORMAT = ((128*1024+ChurchSkinOffset) >> 3) | (TEXTURE_SIZE_256 << 20) |
                     (TEXTURE_SIZE_128 << 23) | (GL_RGB16 << 26);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    glColor(color);
    const Corner *c = corners;
    for (unsigned i = 0; i < batchCount; i++) {
        const Batch *b = &batches[i];
        if (b->palette & (holdsFlauros ? EmptyHandMesh : FlaurosMesh)) {
            c += b->count;
            continue;
        }
        GFX_PAL_FORMAT = 2*(FirstPalette+(b->palette&15));
        glBegin(b->sides == 3 ? GL_TRIANGLES : GL_QUADS);
        for (unsigned j = 0; j < b->count; j++, c++) {
            const int16_t *p = points[c->vertex].xyz;
            glTexCoord2t16(c->u << 4, c->v << 4);
            glVertex3v16(p[0],p[1],p[2]);
        }
        glEnd();
    }
    glPopMatrix(1);
}

void dahliaDrawSubtitle(int bg)
{
    int line = -1;
    for (unsigned i = 0; i < Lines; i++)
        if (age >= cueStart[i] && age < cueEnd[i]) line = i;
    if (line == displayed) return;
    displayed = line;
    if (line < 0) {
        bgHide(bg);
        return;
    }
    uint16_t *pixels = bgGetGfxPtr(bg);
    dmaFillHalfWords(0, pixels, 256*192);
    glyphsDraw(pixels, subtitle[line].letters, subtitle[line].count);
    for (unsigned i = 1; i < 16; i++) BG_PALETTE[i] = subtitle[line].palette[i]&0x7fff;
    bgShow(bg);
}
