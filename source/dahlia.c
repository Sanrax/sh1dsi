// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S01 event 3 and CHRC.DMS playback. Copyright (C) 2026 shdecompilations.
#include "vram_layout.h"
#include <nds.h>
#include "field_audio.h"
#include <stdlib.h>
#include <string.h>
#include "dahlia.h"
#include "actor.h"

enum { DmsFrames = 254, MotionFrames = 227,
       TextureBytes = TextureBankBytes-ChurchSkinOffset, SkinPalettes = ChurchActorPaletteRows,
       FlaurosMesh = 16, EmptyHandMesh = 32,
       HarryApproach = 1704, HarryStops = 1932, DahliaReaches = 3033,
       DahliaSetsDown = 3729, DahliaTurns = 4116, DahliaLeaves = 4446,
       HarryCalls = 4497, SideDoorOpen = 4851, SideDoorClose = 4923, SceneEnd = 4983 };

typedef struct { int16_t camera[7]; SceneActor harry, dahlia; } SceneFrame;
_Static_assert(sizeof(SceneFrame) == 30 && sizeof(ActorPosition) == 6, "Dahlia asset layout");

static const Cinematic church;
static const SceneCue cues[] = {
    {27, 198, 27}, {198, 576, 198}, {576, 741, 576}, {744, 930, 744},
    {930, 1131, 930}, {1131, 1242, 1131}, {1242, 1401, 1242}, {1401, 1626, 1401},
    {1629, 1809, 1629}, {1812, 1932, 1812}, {1986, 2262, 1986}, {2262, 2457, 2262},
    {2457, 2757, 2457}, {2757, 3030, 2757}, {3064, 3340, 3064}, {3340, 3594, 3340},
    {3594, 3836, 3594}, {3879, 4113, 3879}, {4116, 4422, 4116}, {4497, 4677, 4497},
};
static SceneFrame sequence[DmsFrames];
static uint16_t vertexCount, batchCount;
static ActorPosition *poses;
static ActorBatch batches[24];
static ActorCorner corners[1700];

static SceneFrame pose;
static unsigned dahliaFrame, dahliaNext;
static bool holdsFlauros;

static void release(void)
{
    free(poses);
    poses = NULL;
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
    if (ok) ok = uploadTextureBankD(ChurchSkinOffset, texture, TextureBytes,
                                    ActorFirstPalette, palettes, sizeof palettes);
    free(texture);
    if (!ok) return false;

    unsigned count = header.vertices*MotionFrames;
    poses = malloc(count*sizeof *poses);
    if (!poses || fread(poses, sizeof *poses, count, file) != count) return false;
    unsigned total = 0;
    for (unsigned i = 0; i < header.batches; i++) {
        ActorBatch *b = &batches[i];
        if (fread(b, sizeof *b, 1, file) != 1 || (b->palette & ~(FlaurosMesh|EmptyHandMesh)) >= SkinPalettes ||
            (b->sides != 3 && b->sides != 4) || !b->count || b->count%b->sides ||
            b->count > header.corners-total ||
            fread(corners+total, sizeof corners[0], b->count, file) != b->count) return false;
        total += b->count;
    }
    if (total != header.corners) return false;
    for (unsigned i = 0; i < total; i++)
        if (corners[i].vertex >= header.vertices || corners[i].v >= 128) return false;
    vertexCount = header.vertices;
    batchCount = header.batches;
    return fgetc(file) == EOF && !ferror(file);
}

static int minimum(int a, int b) { return a < b ? a : b; }

static void updatePose(int age)
{
    // CHRC.DMS cut bounds, rates and waits from func_800CED88.
    static const SceneCut shots[] = {
        {0, 0, 0, 0, 0},
        {HarryApproach, 1, 23, 340, 81636},
        {DahliaReaches, 24, 141, 680, 571624},
        {DahliaTurns, 142, 165, 682, 0},
        {DahliaLeaves, 166, 253, 1023, 0}
    };
    SceneKeys keys = cinematicKeys(shots, sizeof shots/sizeof *shots, age);
    const SceneFrame *a = &sequence[keys.first], *b = &sequence[keys.next];
    for (unsigned i = 0; i < 7; i++)
        pose.camera[i] = cinematicLerp(a->camera[i], b->camera[i], keys.fraction);
    pose.harry = cinematicActor(a->harry, b->harry, keys.fraction);
    pose.dahlia = cinematicActor(a->dahlia, b->dahlia, keys.fraction);
    playerScriptedPose(16*pose.harry.x, 16*pose.harry.z, pose.harry.yaw);
    if (age < HarryApproach) playerChurchFrame(745, (age*136)%(4*4096));
    else if (age < HarryStops) playerChurchFrame(723, minimum(21*4096,(age-HarryApproach)*341));
    else if (age < HarryCalls) playerTick(0, 0, PlayerMove);
    else playerChurchFrame(678, minimum(44*4096,(age-HarryCalls)*1092));

    static const SceneClip clips[] = {
        {0, 0, 15, 341, true},
        {DahliaReaches, 110, 175, 478, false},
        {DahliaSetsDown, 176, 226, 478, false},
        {DahliaTurns, 86, 109, 286, false},
        {DahliaLeaves, 16, 44, 1024, true}
    };
    dahliaFrame = cinematicFrame(clips, sizeof clips/sizeof *clips, age, &dahliaNext);
    holdsFlauros = dahliaFrame >= 144*4096 && dahliaFrame < 198*4096;
}

bool dahliaStart(SceneOpen open)
{
    if (cinematicActive()) return false;
    FILE *scene = open("dahlia");
    if (!scene) return false;
    bool valid = loadScene(scene);
    fclose(scene);
    if (!valid || !cinematicStart(&church, open)) {
        release();
        return false;
    }
    playerStopMovement();
    bgHide(3);
    updatePose(0);
    return true;
}

bool dahliaActive(void) { return cinematicPlaying(&church); }

static CameraPose sceneCamera(const SceneFrame *frame)
{
    const int16_t *c = frame->camera;
    return (CameraPose){16*c[0],16*c[1],16*c[2],16*c[3],16*c[4],16*c[5]};
}

static void finish(bool skipped)
{
    (void)skipped;
    // MAP2_S01 uses the last CHRC camera on both exit paths.
    playerChurchFinish(sceneCamera(&sequence[DmsFrames-1]));
}

static bool advance(unsigned age)
{
    if (age == SideDoorOpen) fieldAudioPlay(HallOpen);
    if (age == SideDoorClose) fieldAudioPlay(HallClose);
    updatePose(age);
    return true;
}

static CameraPose view(void) { return sceneCamera(&pose); }
static int projection(void) { return pose.camera[6]; }

static const Cinematic church = {
    .border = BorderTrackForce,
    .asset = "dahliavoices", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = SceneEnd, .skipFrom = 1, .skipUntil = SceneEnd, .reveal = 24,
    .advance = advance, .view = view, .projection = projection, .finish = finish, .release = release
};

bool dahliaFlaurosPlaced(void) { return cinematicAge() >= 3900 && !holdsFlauros; }

ARM_CODE void dahliaDraw(unsigned fog, unsigned color)
{
    if (cinematicAge() >= SideDoorClose) return;
    static ActorPosition points[384];
    unsigned first = (dahliaFrame >> 12)*vertexCount;
    unsigned next = dahliaNext*vertexCount, mix = dahliaFrame&4095;
    for (unsigned i = 0; i < vertexCount; i++)
        for (unsigned axis = 0; axis < 3; axis++)
            points[i].xyz[axis] = cinematicLerp(poses[first+i].xyz[axis], poses[next+i].xyz[axis], mix);
    RoomOrigin origin = roomOrigin();
    glPushMatrix();
    glTranslatef32(8*pose.dahlia.x-origin.x/2, -8*pose.dahlia.y, origin.z/2-8*pose.dahlia.z);
    glRotateYi(-8*pose.dahlia.yaw);
    GFX_TEX_FORMAT = ((TextureBankBytes+ChurchSkinOffset) >> 3) | (TEXTURE_SIZE_256 << 20) |
                     (TEXTURE_SIZE_128 << 23) | (GL_RGB16 << 26);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    glColor(color);
    actorSubmitMesh(points, corners, batches, batchCount, ActorFirstPalette, 15,
                    holdsFlauros ? EmptyHandMesh : FlaurosMesh);
    glPopMatrix(1);
}
