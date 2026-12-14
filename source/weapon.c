// SPDX-License-Identifier: GPL-3.0-only
// Weapon animation and attack data from the USA 1.1 decompilation.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "firearm.h"
#include "lighting.h"

enum { FirstFrame = 570, FrameBytes = 156, MeshCount = 4, EffectCount = 3 };
_Static_assert(sizeof(RoomVertex) == 8, "equipped mesh layout");

// Only the equipped model is resident. Its PCM may still be playing on ARM7
// when a paused player changes equipment or loads a different notebook.
static struct {
    const WeaponModel *model;
    uint8_t *data, *samples;
    const RoomVertex *vertices;
    AudioTone effects[EffectCount];
    uint16_t counts[MeshCount];
} asset;

static ItemId equipped;
static bool readyLatched;

static void selectWeapon(ItemId item)
{
    weaponInterrupt();
    if (item == equipped) return;
    audioFree(asset.samples);
    free(asset.data);
    memset(&asset, 0, sizeof asset);
    equipped = item;
    asset.model = firearmModel(item);
}

bool weaponPrepare(const char *dir)
{
    const WeaponModel *model = asset.model;
    if (!equipped || asset.data) return true;
    if (!model) return false;
    char path[64];
    int length = snprintf(path, sizeof path, "%s/%s.dat", dir, model->asset);
    if (length < 0 || (size_t)length >= sizeof path) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;

    struct { char magic[4]; uint32_t bytes; uint16_t counts[MeshCount]; } header;
    bool valid = fread(&header, sizeof header, 1, file) == 1 && !memcmp(header.magic, "SHWG", 4) &&
                 header.bytes && header.bytes <= 128*1024 && !(header.bytes & 3);
    unsigned vertices = 0;
    for (unsigned i = 0; valid && i < MeshCount; i++) {
        unsigned count = header.counts[i];
        valid = count <= 128 && count % (i%2 ? 4 : 3) == 0;
        vertices += count;
    }
    size_t motionBytes = (model->lastFrame-FirstFrame+1)*FrameBytes;
    size_t meshBytes = vertices*sizeof(RoomVertex);
    size_t bytes = motionBytes+meshBytes;
    uint8_t *data = valid ? malloc(bytes) : NULL;
    uint8_t *pcm = NULL;
    if (data && fread(data, bytes, 1, file) == 1)
        pcm = audioReadBank(file, asset.effects, EffectCount, header.bytes);
    valid = pcm && fgetc(file) == EOF && !ferror(file);
    if (fclose(file)) valid = false;
    if (!valid) {
        free(pcm);
        free(data);
        return false;
    }
    asset.data = data;
    asset.samples = pcm;
    asset.vertices = (const RoomVertex *)(data+motionBytes);
    memcpy(asset.counts, header.counts, sizeof asset.counts);
    return true;
}

void weaponCollect(ItemId item)
{
    if (!firearmModel(item)) return;
    firearmCollect(item);
    selectWeapon(item);
}

ItemId weaponEquipped(void) { return equipped; }

bool weaponToggleEquip(ItemId item)
{
    if (!firearmModel(item) || !inventoryAmount(item)) return false;
    selectWeapon(equipped == item ? ItemNone : item);
    return true;
}

void weaponSave(GameState *point)
{
    point->equippedWeapon = equipped;
    firearmSave(point);
}

void weaponRestore(const GameState *point)
{
    selectWeapon(point->equippedWeapon);
    firearmRestore(point);
}

void weaponPlayEffect(unsigned id)
{
    const AudioTone *tone = &asset.effects[id];
    audioPlayOwned(asset.samples, asset.samples+tone->offset, tone->bytes, tone->rate,
                   tone->volume, tone->pan, false, 0);
}

bool weaponActive(void) { return firearmActive(); }

void weaponInterrupt(void)
{
    readyLatched = false;
    firearmInterrupt();
}

bool weaponReadyInput(bool available, bool toggle, bool held, bool pressed)
{
    if (!available || !toggle) readyLatched = false;
    else if (pressed) readyLatched = !readyLatched;
    return available && (toggle ? readyLatched : held);
}

bool weaponVisible(void)
{
    return asset.data && (weaponActive() || asset.model->visibleAtRest);
}

const CombatFirearm *weaponTick(bool aim, bool trigger)
{
    return asset.data ? firearmTick(aim, trigger) : NULL;
}

WeaponPose weaponPose(void)
{
    return firearmPose();
}

WeaponPose weaponSample(int frame, int weight)
{
    unsigned first = frame >> 12;
    unsigned next = first < asset.model->lastFrame ? first+1 : first;
    const int8_t *motion = (const int8_t *)asset.data;
    return (WeaponPose){motion+(first-FirstFrame)*FrameBytes, motion+(next-FirstFrame)*FrameBytes, frame & 4095, weight};
}

static void drawMesh(const RoomVertex *vertices, unsigned count, GL_GLBEGIN_ENUM primitive)
{
    glBegin(primitive);
    for (unsigned i = 0; i < count; i++) {
        const RoomVertex *v = &vertices[i];
        glTexCoord2t16(v->u << 4, v->v << 4);
        glVertex3v16(v->x*8, -v->y*8, -v->z*8);
    }
    glEnd();
}

void weaponDraw(unsigned firstPalette, unsigned fog)
{
    const RoomVertex *vertices = asset.vertices;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    for (unsigned i = 0; i < MeshCount; i++) {
        if (!asset.counts[i]) continue;
        GFX_PAL_FORMAT = 2*(firstPalette+(i < 2 ? 8 : asset.model->palette));
        drawMesh(vertices, asset.counts[i], i%2 ? GL_QUADS : GL_TRIANGLES);
        vertices += asset.counts[i];
    }
}
