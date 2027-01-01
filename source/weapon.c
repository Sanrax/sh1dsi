// SPDX-License-Identifier: GPL-3.0-only
// Weapon animation and attack data from the USA 1.1 decompilation.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "firearm.h"
#include "lighting.h"
#include "melee.h"
#include "vram_layout.h"

enum { FirstFrame = 568, FrameBytes = 156, MeshCount = 5, EffectCount = 3 };
_Static_assert(sizeof(RoomVertex) == 8, "equipped mesh layout");

typedef struct { uint16_t count; uint8_t palette, sides; } Mesh;
typedef struct {
    char magic[4];
    uint32_t bytes;
    uint16_t lastFrame;
    uint8_t meshes, sounds;
    Mesh batches[MeshCount];
} Header;
_Static_assert(sizeof(Header) == 32, "equipped asset header");

// Only the equipped model is resident. Its PCM may still be playing on ARM7
// when a paused player changes equipment or loads a different notebook.
static struct {
    const WeaponModel *model;
    uint8_t *data, *samples;
    const RoomVertex *vertices;
    AudioTone effects[EffectCount];
    uint16_t repeat[EffectCount];
    Mesh batches[MeshCount];
    unsigned meshes;
    bool melee;
} asset;

static bool readyLatched;

enum { ContactLoop, EngineLoop, DrillLoop, MotorTicks = 60*60, FadeTicks = 32 };
static struct {
    int channel[EffectCount];
    unsigned ticks, contact;
    bool muted;
} motor;

static bool motorModel(void)
{
    return activeGame.equippedWeapon == ItemChainsaw || activeGame.equippedWeapon == ItemRockDrill;
}

static void selectWeapon(ItemId item)
{
    weaponInterrupt();
    activeGame.equippedWeapon = item;
    const WeaponModel *melee = meleeModel(item);
    const WeaponModel *model = melee ? melee : firearmModel(item);
    if (model == asset.model) return;
    audioFree(asset.samples);
    free(asset.data);
    memset(&asset, 0, sizeof asset);
    asset.model = model;
    asset.melee = melee != NULL;
}

bool weaponPrepare(const char *dir)
{
    const WeaponModel *model = asset.model;
    if (!activeGame.equippedWeapon || asset.data) return true;
    if (!model) return false;
    char path[64];
    int length = snprintf(path, sizeof path, "%s/%s.dat", dir, model->asset);
    if (length < 0 || (size_t)length >= sizeof path) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;

    const char *magic = asset.melee ? "SHW3" : "SHF3";
    unsigned sounds = firearmAmmunition(activeGame.equippedWeapon) ? EffectCount : 1;
    if (motorModel()) {
        magic = "SHP2";
        sounds = activeGame.equippedWeapon == ItemChainsaw ? 2 : 3;
    }
    Header header;
    bool valid = fread(&header, sizeof header, 1, file) == 1 &&
                 !memcmp(header.magic, magic, 4) &&
                 header.lastFrame == model->lastFrame && header.meshes && header.meshes <= MeshCount &&
                 header.sounds == sounds &&
                 header.bytes && header.bytes <= 128*1024 && !(header.bytes & 3);
    unsigned vertices = 0;
    for (unsigned i = 0; valid && i < header.meshes; i++) {
        Mesh batch = header.batches[i];
        vertices += batch.count;
        valid = batch.count && vertices <= 384 && batch.palette < HarryPaletteRows &&
                (batch.sides == 3 || batch.sides == 4) && !(batch.count % batch.sides);
    }
    if (valid) valid = asset.melee ? meleeLoad(file, model->lastFrame) : firearmLoad(file, model->lastFrame);
    if (valid && motorModel()) {
        uint16_t padding;
        valid = fread(asset.repeat, sizeof asset.repeat, 1, file) == 1 &&
                fread(&padding, sizeof padding, 1, file) == 1 && !padding;
    }
    size_t motionBytes = (model->lastFrame-FirstFrame+1)*FrameBytes;
    size_t meshBytes = vertices*sizeof(RoomVertex);
    size_t bytes = motionBytes+meshBytes;
    uint8_t *data = valid ? malloc(bytes) : NULL;
    uint8_t *pcm = NULL;
    if (data && fread(data, bytes, 1, file) == 1)
        pcm = audioReadBank(file, asset.effects, header.sounds, header.bytes);
    valid = pcm && fgetc(file) == EOF && !ferror(file);
    if (valid && motorModel()) {
        for (unsigned i = 0; i < header.sounds; i++)
            if (!asset.repeat[i] || asset.repeat[i]*4u >= asset.effects[i].bytes) valid = false;
    }
    if (fclose(file)) valid = false;
    if (!valid) {
        free(pcm);
        free(data);
        return false;
    }
    asset.data = data;
    asset.samples = pcm;
    asset.vertices = (const RoomVertex *)(data+motionBytes);
    asset.meshes = header.meshes;
    memcpy(asset.batches, header.batches, sizeof asset.batches);
    return true;
}

WeaponStock weaponStock(ItemId item)
{
    ItemId weapon = firearmForItem(item);
    if (!weapon) return (WeaponStock){0};
    return (WeaponStock){firearmAmmunition(weapon), firearmLoaded(weapon), firearmCanReload(weapon)};
}

bool weaponReload(ItemId item)
{
    return firearmReload(firearmForItem(item));
}

// The PS1 checks special items on entering Status. A full inventory
// can try again on its next visit without losing the ending unlock.
void weaponCheckUnlocks(void)
{
    if (firearmBlasterUnlocked() && !inventoryAmount(ItemHyperBlaster)) inventoryAdd(ItemHyperBlaster, 1);
}

const CombatFirearm *weaponBeam(void)
{
    return activeGame.equippedWeapon == ItemHyperBlaster && asset.data ? firearmBeam() : NULL;
}

void weaponCollect(ItemId item)
{
    if (item == ItemHyperBlaster && !firearmBlasterUnlocked()) return;
    if (!firearmModel(item) && !meleeModel(item)) return;
    // Inventory_AddSpecialItem leaves the equipped weapon unchanged.
    firearmCollect(item);
}

ItemId weaponEquipped(void) { return activeGame.equippedWeapon; }

bool weaponToggleEquip(ItemId item)
{
    if (item == ItemHyperBlaster && !firearmBlasterUnlocked()) return false;
    if ((!firearmModel(item) && !meleeModel(item)) || !inventoryAmount(item)) return false;
    selectWeapon(activeGame.equippedWeapon == item ? ItemNone : item);
    return true;
}

void weaponRestore(void)
{
    selectWeapon(activeGame.equippedWeapon);
    firearmRestore();
}

// Keep short effects until the next half-rate player update. Muting SE
// must not silence the weapon for NPCs (Player_UpperBodyUpdate).
static unsigned noise;

unsigned weaponTakeNoise(void)
{
    unsigned result = noise;
    noise = 0;
    return result;
}

void weaponPlayEffect(unsigned id)
{
    if (asset.melee) noise = 64;
    else if (id == 0) noise = 200;
    else if (id == 2) noise = 32;
    const AudioTone *tone = &asset.effects[id];
    audioPlayOwned(asset.samples, asset.samples+tone->offset, tone->bytes, tone->rate,
                   tone->volume, tone->pan, false, 0);
}

// Game_GasWeaponSfxUpdate owns up to three loops. Keep the timer running
// with the tool lowered, and freeze it with the rest of the field in Status.
static void motorLoop(unsigned id, unsigned level)
{
    const AudioTone *tone = &asset.effects[id];
    unsigned volume = tone->volume*level/255;
    int handle = motor.channel[id];
    if (!level) {
        audioStop(handle);
        motor.channel[id] = 0;
        return;
    }
    if (!audioOwnsChannel(handle)) {
        unsigned repeat = asset.repeat[id];
        handle = audioPlayOwned(asset.samples, asset.samples+tone->offset, tone->bytes-repeat*4,
                                tone->rate, volume, tone->pan, true, repeat);
        motor.channel[id] = handle;
    } else if (motor.muted || id == ContactLoop || level < FadeTicks) {
        audioSetVolume(handle, volume);
    }
    if (id == DrillLoop && level < FadeTicks)
        audioSetRate(handle, tone->rate*(96+level)/128);
}

void weaponSilence(void)
{
    if (!motor.ticks || motor.muted) return;
    for (unsigned i = 0; i < EffectCount; i++) audioSetVolume(motor.channel[i], 0);
    motor.muted = true;
}

bool weaponPowered(void) { return motor.ticks > FadeTicks; }

void weaponStartMotor(void)
{
    motor.ticks = MotorTicks+FadeTicks;
    motorLoop(EngineLoop, 32);
}

void weaponMotorContact(void)
{
    if (!weaponPowered()) return;
    motor.contact = 128;
    motorLoop(ContactLoop, motor.contact);
}

static void motorTick(void)
{
    --motor.ticks;
    if (motor.contact) {
        motor.contact = motor.contact > 9 && weaponPowered() ? motor.contact-9 : 0;
        motorLoop(ContactLoop, motor.contact);
    }
    if (weaponPowered()) motorLoop(EngineLoop, 32);
    else if (motor.ticks == FadeTicks) motorLoop(EngineLoop, 0);
    if (activeGame.equippedWeapon == ItemRockDrill && motor.ticks <= MotorTicks+FadeTicks-2)
        motorLoop(DrillLoop, motor.ticks < FadeTicks ? motor.ticks : FadeTicks);
    motor.muted = false;
}

bool weaponActive(void) { return asset.melee ? meleeActive() : firearmActive(); }
bool weaponCanFinish(bool aim)
{
    return asset.melee ? !meleeAttacking() : !aim && !firearmActive();
}

bool weaponSwinging(void) { return asset.melee && meleeAttacking(); }
bool weaponLocksMovement(void) { return asset.melee && meleeFullBody(); }

bool weaponLocksWalking(void)
{
    return weaponActive() && (activeGame.equippedWeapon == ItemHammer || activeGame.equippedWeapon == ItemKatana ||
                              activeGame.equippedWeapon == ItemRockDrill || activeGame.equippedWeapon == ItemHuntingRifle);
}

int weaponAttackSpeed(int speed, int dt)
{
    return asset.melee ? meleeAttackSpeed(speed, dt) : 0;
}

void weaponInterrupt(void)
{
    readyLatched = false;
    if (motor.ticks) {
        for (unsigned i = 0; i < EffectCount; i++) audioStop(motor.channel[i]);
        memset(&motor, 0, sizeof motor);
    }
    firearmInterrupt();
    meleeInterrupt();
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

WeaponAttack weaponTick(bool aim, bool trigger, bool moving, int walk)
{
    if (!asset.data) return (WeaponAttack){0};
    if (motor.ticks) motorTick();
    if (!aim && !weaponActive()) return (WeaponAttack){0};
    if (asset.melee) return (WeaponAttack){.strike=meleeTick(aim, trigger, moving, walk)};
    return (WeaponAttack){.shot=firearmTick(aim, trigger)};
}

WeaponPose weaponPose(void)
{
    return asset.melee ? meleePose() : firearmPose();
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
    for (unsigned i = 0; i < asset.meshes; i++) {
        Mesh batch = asset.batches[i];
        GFX_PAL_FORMAT = 2*(firstPalette+batch.palette);
        drawMesh(vertices, batch.count, batch.sides == 4 ? GL_QUADS : GL_TRIANGLES);
        vertices += batch.count;
    }
}
