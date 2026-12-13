// SPDX-License-Identifier: GPL-3.0-only
// Weapon animation and attack data from the USA 1.1 decompilation.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "firearm.h"
#include "lighting.h"

enum { Handgun, Shotgun, FirearmCount };
enum { Shot, ReloadSound, EmptyClick, EffectCount };
enum { FirstFrame = 570, FrameBytes = 156, MeshCount = 4 };
typedef enum { Lowered, Raising, Aiming, Firing, Recovering, Reloading, Lowering, Repeating } FirearmPhase;
typedef struct {
    ItemId weapon, ammo;
    const char *asset;
    unsigned capacity, lastFrame, modelPalette;
    unsigned raiseAge, fireAge, holdAge, releaseAge, dryAge;
    unsigned repeatAge, dryRepeatAge, recoverAge, reloadSoundAge, reloadAge, lowerAge;
    int raiseRate, shotRate, reloadRate;
    CombatFirearm ballistics;
} FirearmSpec;

static const FirearmSpec specs[FirearmCount] = {
    [Handgun] = {
        .weapon = ItemHandgun, .ammo = ItemHandgunBullets, .asset = "handgun", .capacity = HandgunCapacity,
        .lastFrame = 658, .modelPalette = 6,
        .raiseAge = 20, .fireAge = 34, .holdAge = 62, .releaseAge = 62, .dryAge = 46,
        .repeatAge = 32, .dryRepeatAge = 14, .recoverAge = 22, .reloadSoundAge = 76,
        .reloadAge = 110, .lowerAge = 30, .raiseRate = 35, .shotRate = 25, .reloadRate = 30,
        .ballistics = {.range = 12*4096, .aimRange = 10*4096, .aimAngle = 569,
                       .muzzleY = -5440, .muzzleAhead = 768, .pellets = 1, .spread = 68, .pelletDamage = 100}
    },
    [Shotgun] = {
        .weapon = ItemShotgun, .ammo = ItemShotgunShells, .asset = "shotgun", .capacity = ShotgunCapacity,
        .lastFrame = 641, .modelPalette = 10,
        .raiseAge = 18, .fireAge = 36, .holdAge = 68, .releaseAge = 66, .dryAge = 48,
        .repeatAge = 34, .recoverAge = 18, .reloadSoundAge = 85, .reloadAge = 130, .lowerAge = 24,
        .raiseRate = 40, .shotRate = 22, .reloadRate = 17,
        .ballistics = {.range = 12*4096, .aimRange = 10*4096, .aimAngle = 569,
                       .muzzleY = -5440, .muzzleAhead = 768, .pellets = 12, .spread = 170,
                       .ringStep = 341, .ringAdvance = 5*341, .pelletDamage = 50}
    }
};

typedef struct {
    uint32_t offset, bytes;
    uint16_t rate;
    uint8_t volume, pan;
} Tone;
_Static_assert(sizeof(RoomVertex) == 8 && sizeof(Tone) == 12, "firearm asset layout");

typedef struct {
    uint8_t *data;
    const RoomVertex *vertices;
    const Tone *effects;
    const uint8_t *samples;
    uint16_t counts[MeshCount];
} FirearmAsset;

static FirearmAsset assets[FirearmCount];
static unsigned magazines[FirearmCount];
static ItemId equipped;
static unsigned firearmAge;
static FirearmPhase firearmPhase;
static bool emptyShot;

static int firearmIndex(ItemId weapon)
{
    for (unsigned i = 0; i < FirearmCount; i++) if (specs[i].weapon == weapon) return i;
    return -1;
}

bool firearmLoad(const char *dir, ItemId weapon)
{
    int index = firearmIndex(weapon);
    if (index < 0) return false;
    FirearmAsset *asset = &assets[index];
    if (asset->data) return true;
    const FirearmSpec *spec = &specs[index];
    char path[64];
    int length = snprintf(path, sizeof path, "%s/%s.dat", dir, spec->asset);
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
    size_t motionBytes = (spec->lastFrame-FirstFrame+1)*FrameBytes;
    size_t meshBytes = vertices*sizeof(RoomVertex);
    size_t sampleStart = motionBytes+meshBytes+EffectCount*sizeof(Tone);
    size_t bytes = valid ? sampleStart+header.bytes : 0;
    uint8_t *data = bytes ? malloc(bytes) : NULL;
    valid = data && fread(data, bytes, 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
    const Tone *tones = data ? (const Tone *)(data+motionBytes+meshBytes) : NULL;
    for (unsigned i = 0; valid && i < EffectCount; i++) {
        const Tone *tone = &tones[i];
        valid = tone->bytes && tone->rate && tone->volume <= 127 && tone->pan <= 127 &&
                !((tone->offset | tone->bytes) & 3) && tone->offset <= header.bytes &&
                tone->bytes <= header.bytes-tone->offset;
    }
    if (fclose(file)) valid = false;
    if (!valid) {
        free(data);
        return false;
    }
    *asset = (FirearmAsset){data, (const RoomVertex *)(data+motionBytes), tones, data+sampleStart, {0}};
    memcpy(asset->counts, header.counts, sizeof asset->counts);
    DC_FlushRange(asset->samples, header.bytes);
    return true;
}

void firearmCollect(ItemId weapon)
{
    int index = firearmIndex(weapon);
    if (index < 0) return;
    magazines[index] = specs[index].capacity;
    equipped = weapon;
    firearmInterrupt();
}

ItemId firearmEquipped(void) { return equipped; }

bool firearmToggleEquip(ItemId weapon)
{
    if (firearmIndex(weapon) < 0 || !inventoryAmount(weapon)) return false;
    equipped = equipped == weapon ? ItemNone : weapon;
    firearmInterrupt();
    return true;
}

ItemId firearmForItem(ItemId item)
{
    for (unsigned i = 0; i < FirearmCount; i++) {
        if (specs[i].ammo == item || specs[i].weapon == item) return specs[i].weapon;
    }
    return ItemNone;
}

ItemId firearmAmmunition(ItemId weapon)
{
    int index = firearmIndex(weapon);
    return index < 0 ? ItemNone : specs[index].ammo;
}

unsigned firearmLoaded(ItemId weapon)
{
    int index = firearmIndex(weapon);
    return index < 0 ? 0 : magazines[index];
}

bool firearmCanReload(ItemId weapon)
{
    int index = firearmIndex(weapon);
    return index >= 0 && inventoryAmount(weapon) && magazines[index] < specs[index].capacity && inventoryAmount(specs[index].ammo);
}

bool firearmReload(ItemId weapon)
{
    int index = firearmIndex(weapon);
    if (index < 0 || !inventoryAmount(weapon)) return false;
    unsigned amount = specs[index].capacity-magazines[index];
    unsigned reserve = inventoryAmount(specs[index].ammo);
    if (amount > reserve) amount = reserve;
    if (!inventoryRemove(specs[index].ammo, amount)) return false;
    magazines[index] += amount;
    return true;
}

void firearmSave(GameState *point)
{
    point->handgunLoaded = magazines[Handgun];
    point->shotgunLoaded = magazines[Shotgun];
    point->equippedWeapon = equipped;
}

void firearmRestore(const GameState *point)
{
    magazines[Handgun] = point->handgunLoaded;
    magazines[Shotgun] = point->shotgunLoaded;
    equipped = point->equippedWeapon;
    firearmInterrupt();
}

static void playEffect(const FirearmAsset *asset, unsigned id)
{
    const Tone *tone = &asset->effects[id];
    audioPlay(asset->samples+tone->offset, tone->bytes, tone->rate, tone->volume, tone->pan, false, 0);
}

static void setPhase(FirearmPhase next)
{
    firearmPhase = next;
    firearmAge = 0;
}

static void continueFire(unsigned index, bool held)
{
    const FirearmSpec *spec = &specs[index];
    FirearmPhase next = Recovering;
    if (held) {
        if (magazines[index]) next = Repeating;
        else if (inventoryAmount(spec->ammo)) next = Reloading;
        else if (spec->dryRepeatAge) next = Repeating;
    }
    setPhase(next);
}

bool firearmActive(void) { return firearmPhase != Lowered; }
static bool readyLatched;

void firearmInterrupt(void)
{
    readyLatched = false;
    setPhase(Lowered);
}

bool firearmReadyInput(bool available, bool toggle, bool held, bool pressed)
{
    if (!available || !toggle) readyLatched = false;
    else if (pressed) readyLatched = !readyLatched;
    return available && (toggle ? readyLatched : held);
}

bool firearmVisible(void)
{
    return firearmActive() || (equipped == ItemHandgun && assets[Handgun].data);
}

const CombatFirearm *firearmTick(bool aim, bool trigger)
{
    int index = firearmIndex(equipped);
    if (index < 0 || !assets[index].data) return NULL;
    const FirearmSpec *spec = &specs[index];
    const FirearmAsset *asset = &assets[index];
    unsigned *magazine = &magazines[index];
    bool fired = false;
    bool held = aim && trigger;
    ++firearmAge;
    switch (firearmPhase) {
    case Lowered:
        if (aim) {
            // The original aim-start transition tops up the loaded weapon.
            firearmReload(equipped);
            setPhase(Raising);
        }
        break;
    case Raising:
        if (firearmAge >= spec->raiseAge) setPhase(aim ? Aiming : Lowering);
        break;
    case Aiming:
        if (!aim) setPhase(Lowering);
        else if (trigger && !*magazine && inventoryAmount(spec->ammo)) setPhase(Reloading);
        else if (trigger) {
            emptyShot = !*magazine;
            setPhase(Firing);
        }
        break;
    case Firing:
        if (firearmAge == spec->fireAge) {
            if (!emptyShot) {
                --*magazine;
                fired = true;
            }
            playEffect(asset, emptyShot ? EmptyClick : Shot);
        }
        if (firearmAge >= (emptyShot ? spec->dryAge : held ? spec->holdAge : spec->releaseAge))
            continueFire(index, held && (!emptyShot || spec->dryRepeatAge));
        break;
    case Repeating:
        if (firearmAge == 2) {
            emptyShot = !*magazine;
            if (!emptyShot) {
                --*magazine;
                fired = true;
            }
            playEffect(asset, emptyShot ? EmptyClick : Shot);
        }
        if (firearmAge >= (emptyShot ? spec->dryRepeatAge : spec->repeatAge)) continueFire(index, held);
        break;
    case Recovering:
        if (firearmAge >= spec->recoverAge) setPhase(aim ? Aiming : Lowering);
        break;
    case Reloading:
        if (firearmAge == spec->reloadSoundAge) playEffect(asset, ReloadSound);
        if (firearmAge >= spec->reloadAge) {
            firearmReload(equipped);
            setPhase(aim ? Aiming : Lowering);
        }
        break;
    case Lowering:
        if (firearmAge >= spec->lowerAge) setPhase(Lowered);
        break;
    }
    return fired ? &spec->ballistics : NULL;
}

FirearmPose firearmPose(void)
{
    if (!firearmActive()) return (FirearmPose){0};
    unsigned index = firearmIndex(equipped);
    const FirearmSpec *spec = &specs[index];
    int frame = 579*4096, weight = 4096;
    switch (firearmPhase) {
    case Raising:
        frame = 570*4096 + (int)firearmAge*spec->raiseRate*4096/60;
        if (frame > 579*4096) frame = 579*4096;
        if (firearmAge < 4) weight = (int)(firearmAge+1)*1024;
        break;
    case Firing:
        frame = 582*4096 + (int)firearmAge*spec->shotRate*4096/60;
        if (frame > 604*4096) frame = 604*4096;
        break;
    case Repeating:
        frame = 594*4096 + (int)firearmAge*spec->shotRate*4096/60;
        if (frame > 604*4096) frame = 604*4096;
        break;
    case Recovering:
        frame = 592*4096 - (int)firearmAge*spec->raiseRate*4096/60;
        if (frame < 579*4096) frame = 579*4096;
        break;
    case Reloading:
        frame = 605*4096 + (int)firearmAge*spec->reloadRate*4096/60;
        if (frame > (int)spec->lastFrame*4096) frame = spec->lastFrame*4096;
        break;
    case Lowering:
        frame = 579*4096 - (int)firearmAge*spec->raiseRate*4096/60;
        if (frame < 570*4096) frame = 570*4096;
        if (firearmAge > spec->lowerAge-6) weight = (int)(spec->lowerAge-firearmAge)*4096/6;
        break;
    default:
        break;
    }
    unsigned first = frame >> 12;
    unsigned next = first < spec->lastFrame ? first+1 : first;
    const int8_t *motion = (const int8_t *)assets[index].data;
    return (FirearmPose){motion+(first-FirstFrame)*FrameBytes, motion+(next-FirstFrame)*FrameBytes, frame & 4095, weight};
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

void firearmDraw(unsigned firstPalette, unsigned fog)
{
    unsigned index = firearmIndex(equipped);
    const FirearmAsset *asset = &assets[index];
    const RoomVertex *vertices = asset->vertices;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    for (unsigned i = 0; i < MeshCount; i++) {
        if (!asset->counts[i]) continue;
        GFX_PAL_FORMAT = 2*(firstPalette+(i < 2 ? 8 : specs[index].modelPalette));
        drawMesh(vertices, asset->counts[i], i%2 ? GL_QUADS : GL_TRIANGLES);
        vertices += asset->counts[i];
    }
}
