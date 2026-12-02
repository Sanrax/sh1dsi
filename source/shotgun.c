// SPDX-License-Identifier: GPL-3.0-only
// Keyframes and aim, attack and reload transitions from Player_UpperBodyUpdate.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include "audio.h"
#include <stdlib.h>
#include <string.h>
#include "lighting.h"
#include "shotgun.h"

enum { FirstFrame = 570, LastFrame = 641, FireAge = 36, RepeatFireAge = 2, ReloadSoundAge = 85 };
enum { Shot, ReloadSound, EmptyClick, EffectCount };
// The normal-difficulty shotgun profile uses twelve rays with a 15-degree spread.
const CombatFirearm shotgunFirearm = {
    .range = 12*4096, .aimRange = 10*4096, .aimAngle = 569,
    .muzzleY = -5440, .muzzleAhead = 768,
    .pellets = 12, .spread = 170, .ringStep = 341, .ringAdvance = 5*341, .pelletDamage = 50
};

typedef enum { Lowered, Raising, Aiming, Firing, Recovering, Reloading, Lowering, Repeating } ShotgunPhase;
typedef struct {
    uint32_t offset, bytes;
    uint16_t rate;
    uint8_t volume, pan;
} Tone;
_Static_assert(sizeof(RoomVertex) == 8 && sizeof(Tone) == 12, "shotgun asset layout");

static int8_t motion[LastFrame-FirstFrame+1][156];
static RoomVertex gripTriangles[18], gripQuads[64], barrel[64];
static Tone effects[EffectCount];
static uint8_t *samples;
static unsigned magazine, shotgunAge;
static ShotgunPhase shotgunPhase;
static bool emptyShot, equipped;

bool shotgunLoad(const char *dir)
{
    if (samples) return true;
    char path[64];
    int length = snprintf(path, sizeof path, "%s/shotgun.dat", dir);
    if (length < 0 || (size_t)length >= sizeof path) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    struct { char magic[4]; uint32_t bytes; uint16_t counts[4]; } header;
    const uint16_t counts[] = {18, 64, 0, 64};
    bool valid = fread(&header, sizeof header, 1, file) == 1 && !memcmp(header.magic, "SHWG", 4) &&
                 header.bytes && header.bytes <= 128*1024 && !(header.bytes & 3) &&
                 !memcmp(header.counts, counts, sizeof counts) &&
                 fread(motion, sizeof motion, 1, file) == 1 &&
                 fread(gripTriangles, sizeof gripTriangles, 1, file) == 1 &&
                 fread(gripQuads, sizeof gripQuads, 1, file) == 1 &&
                 fread(barrel, sizeof barrel, 1, file) == 1 &&
                 fread(effects, sizeof effects, 1, file) == 1;
    for (unsigned i = 0; valid && i < EffectCount; i++) {
        const Tone *tone = &effects[i];
        valid = tone->bytes && tone->rate && tone->volume <= 127 && tone->pan <= 127 &&
                !((tone->offset | tone->bytes) & 3) && tone->offset <= header.bytes &&
                tone->bytes <= header.bytes-tone->offset;
    }
    if (valid) {
        samples = malloc(header.bytes);
        valid = samples && fread(samples, header.bytes, 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
        if (valid) DC_FlushRange(samples, header.bytes);
        else {
            free(samples);
            samples = NULL;
        }
    }
    fclose(file);
    return valid;
}

void shotgunCollect(void)
{
    magazine = ShotgunCapacity;
    equipped = true;
}

bool shotgunEquipped(void) { return equipped; }
unsigned shotgunLoaded(void) { return magazine; }

bool shotgunToggleEquip(void)
{
    if (!inventoryAmount(ItemShotgun)) return false;
    equipped = !equipped;
    shotgunInterrupt();
    return true;
}

bool shotgunReload(void)
{
    if (!inventoryAmount(ItemShotgun)) return false;
    unsigned amount = ShotgunCapacity-magazine;
    unsigned reserve = inventoryAmount(ItemShotgunShells);
    if (amount > reserve) amount = reserve;
    if (!inventoryRemove(ItemShotgunShells, amount)) return false;
    magazine += amount;
    return true;
}

void shotgunSave(GameState *point)
{
    point->shotgunLoaded = magazine;
    point->equippedWeapon = equipped ? ItemShotgun : ItemNone;
}

void shotgunRestore(const GameState *point)
{
    magazine = point->shotgunLoaded;
    equipped = point->equippedWeapon == ItemShotgun;
    shotgunInterrupt();
}

static void playEffect(unsigned id)
{
    const Tone *effect = &effects[id];
    audioPlay(samples+effect->offset, effect->bytes,
                    effect->rate, effect->volume, effect->pan, false, 0);
}

static void setPhase(ShotgunPhase next)
{
    shotgunPhase = next;
    shotgunAge = 0;
}

static void continueFire(bool held)
{
    if (held && magazine) setPhase(Repeating);
    else if (held && inventoryAmount(ItemShotgunShells)) setPhase(Reloading);
    else setPhase(Recovering);
}

bool shotgunActive(void) { return shotgunPhase != Lowered; }
void shotgunInterrupt(void) { setPhase(Lowered); }

bool shotgunTick(bool aim, bool trigger)
{
    bool fired = false;
    unsigned reserve = inventoryAmount(ItemShotgunShells);
    ++shotgunAge;
    switch (shotgunPhase) {
    case Lowered:
        if (!aim) return false;
        // The original aim-start transition tops up the loaded weapon.
        shotgunReload();
        setPhase(Raising);
        break;
    case Raising:
        if (shotgunAge >= 18) setPhase(aim ? Aiming : Lowering);
        break;
    case Aiming:
        if (!aim) setPhase(Lowering);
        else if (trigger && !magazine && reserve) setPhase(Reloading);
        else if (trigger) {
            emptyShot = !magazine;
            setPhase(Firing);
        }
        break;
    case Firing:
        if (shotgunAge == FireAge) {
            if (!emptyShot) {
                magazine--;
                fired = true;
            }
            playEffect(emptyShot ? EmptyClick : Shot);
        }
        if (shotgunAge >= (emptyShot ? 48u : aim && trigger ? 68u : 66u))
            continueFire(!emptyShot && aim && trigger);
        break;
    case Repeating:
        if (shotgunAge == RepeatFireAge) {
            magazine--;
            playEffect(Shot);
            fired = true;
        }
        if (shotgunAge >= 34) continueFire(aim && trigger);
        break;
    case Recovering:
        if (shotgunAge >= 18) setPhase(aim ? Aiming : Lowering);
        break;
    case Reloading:
        if (shotgunAge == ReloadSoundAge) playEffect(ReloadSound);
        if (shotgunAge >= 130) {
            shotgunReload();
            setPhase(aim ? Aiming : Lowering);
        }
        break;
    case Lowering:
        if (shotgunAge >= 24) setPhase(Lowered);
        break;
    }
    return fired;
}

ShotgunPose shotgunPose(void)
{
    if (!shotgunActive()) return (ShotgunPose){0};
    int frame = 579*4096, weight = 4096;
    switch (shotgunPhase) {
    case Raising:
        frame = 570*4096 + (int)shotgunAge*40*4096/60;
        if (frame > 579*4096) frame = 579*4096;
        if (shotgunAge < 4) weight = (int)(shotgunAge+1)*1024;
        break;
    case Firing:
        frame = 582*4096 + (int)shotgunAge*22*4096/60;
        if (frame > 604*4096) frame = 604*4096;
        break;
    case Repeating:
        frame = 594*4096 + (int)shotgunAge*22*4096/60;
        if (frame > 604*4096) frame = 604*4096;
        break;
    case Recovering:
        frame = 592*4096 - (int)shotgunAge*40*4096/60;
        break;
    case Reloading:
        frame = 605*4096 + (int)shotgunAge*17*4096/60;
        break;
    case Lowering:
        frame = 579*4096 - (int)shotgunAge*40*4096/60;
        if (frame < 570*4096) frame = 570*4096;
        if (shotgunAge > 18) weight = (int)(24-shotgunAge)*4096/6;
        break;
    default:
        break;
    }
    unsigned index = (unsigned)(frame >> 12)-FirstFrame;
    unsigned next = index+1 < sizeof motion/sizeof motion[0] ? index+1 : index;
    return (ShotgunPose){motion[index], motion[next], frame & 4095, weight};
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

void shotgunDraw(unsigned firstPalette, unsigned fog)
{
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    GFX_PAL_FORMAT = 2*(firstPalette+8);
    drawMesh(gripTriangles, sizeof gripTriangles/sizeof gripTriangles[0], GL_TRIANGLES);
    drawMesh(gripQuads, sizeof gripQuads/sizeof gripQuads[0], GL_QUADS);
    GFX_PAL_FORMAT = 2*(firstPalette+10);
    drawMesh(barrel, sizeof barrel/sizeof barrel[0], GL_QUADS);
}
