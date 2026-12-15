// SPDX-License-Identifier: GPL-3.0-only
// Weapon animation and attack data from the USA 1.1 decompilation.
// Copyright (C) 2026 shdecompilations
#include <stddef.h>
#include "firearm.h"

enum { Handgun, Shotgun, Rifle, Blaster, FirearmCount };
enum { Shot, ReloadSound, EmptyClick };
typedef enum { Lowered, Raising, Aiming, Firing, Recovering, Reloading, Lowering, Repeating } FirearmPhase;
typedef struct {
    ItemId weapon, ammo;
    WeaponModel model;
    unsigned capacity;
    unsigned raiseAge, fireAge, holdAge, releaseAge, dryAge;
    unsigned repeatAge, dryRepeatAge, recoverAge, reloadSoundAge, reloadAge, lowerAge;
    unsigned shotLead; // ticks before entering the first attack clip
} FirearmSpec;

static const FirearmSpec specs[FirearmCount] = {
    [Handgun] = {
        .weapon = ItemHandgun, .ammo = ItemHandgunBullets, .capacity = HandgunCapacity,
        .model = {"handgun", 658, true},
        .raiseAge = 20, .fireAge = 34, .holdAge = 62, .releaseAge = 62, .dryAge = 46,
        .repeatAge = 32, .dryRepeatAge = 14, .recoverAge = 22, .reloadSoundAge = 76,
        .reloadAge = 110, .lowerAge = 30
    },
    [Shotgun] = {
        .weapon = ItemShotgun, .ammo = ItemShotgunShells, .capacity = ShotgunCapacity,
        .model = {"shotgun", 641, false},
        .raiseAge = 18, .fireAge = 36, .holdAge = 68, .releaseAge = 66, .dryAge = 48,
        .repeatAge = 34, .recoverAge = 18, .reloadSoundAge = 85, .reloadAge = 130, .lowerAge = 24
    },
    [Rifle] = {
        .weapon = ItemHuntingRifle, .ammo = ItemRifleShells, .capacity = RifleCapacity,
        .model = {"rifle", 642, false},
        .raiseAge = 28, .fireAge = 6, .holdAge = 47, .releaseAge = 44, .dryAge = 23,
        .repeatAge = 43, .dryRepeatAge = 19, .recoverAge = 2, .reloadSoundAge = 74,
        .reloadAge = 105, .lowerAge = 36, .shotLead = 4
    },
    [Blaster] = {
        .weapon = ItemHyperBlaster, .model = {"hprgun", 579, true},
        .raiseAge = 21, .fireAge = 11, .holdAge = 29, .releaseAge = 26,
        .repeatAge = 20, .recoverAge = 2, .lowerAge = 26, .shotLead = 5
    }
};

// Player_WeaponUpdate remaps the same actions to different absolute keyframes.
// Keep only the six clips and attack record for the currently equipped bank.
enum { Raise, Fire, Repeat, Recover, Reload, Lower, ClipCount };
typedef struct {
    WeaponClip clips[ClipCount];
    uint16_t range, damage;
    uint8_t rays, error, ring, blood;
} Profile;
_Static_assert(sizeof(Profile) == 44, "firearm asset layout");
static Profile profile;
static CombatFirearm attack;

bool firearmLoad(FILE *file, unsigned lastFrame)
{
    if (fread(&profile, sizeof profile, 1, file) != 1) return false;
    for (unsigned i = 0; i < ClipCount; i++) {
        WeaponClip c = profile.clips[i];
        int rate = i == Lower || i == Recover ? -c.rate : c.rate;
        if (c.start < 568 || c.start > c.end || c.end > lastFrame || rate <= 0 || rate > 60) return false;
    }
    unsigned divisions = profile.ring & 15;
    if (!profile.range || !profile.damage || profile.damage > 1000 || !profile.rays ||
        profile.rays > 12 || profile.blood > 3 ||
        (profile.rays == 1 ? profile.ring != 0 : divisions != profile.rays)) return false;
    // D_800AFD1C[0] covers a full revolution for a single ray.
    int step = divisions ? 4096/divisions : 4096;
    attack = (CombatFirearm){
        .range = profile.range, .aimRange = 10*4096, .aimAngle = 569,
        .muzzleY = -5440, .muzzleAhead = 768, .pellets = profile.rays, .spread = profile.error,
        .ringStep = step, .ringAdvance = step*(profile.ring >> 4),
        .pelletDamage = profile.damage, .blood = profile.blood
    };
    return true;
}

static unsigned magazines[FirearmCount];
static unsigned firearmAge, aimTicks;
static FirearmPhase firearmPhase;
static bool emptyShot;
static BeamColor beamColor;

static int firearmIndex(ItemId weapon)
{
    for (unsigned i = 0; i < FirearmCount; i++) if (specs[i].weapon == weapon) return i;
    return -1;
}

const WeaponModel *firearmModel(ItemId weapon)
{
    int index = firearmIndex(weapon);
    return index < 0 ? NULL : &specs[index].model;
}

void firearmCollect(ItemId weapon)
{
    int index = firearmIndex(weapon);
    if (index >= 0 && specs[index].ammo) magazines[index] = specs[index].capacity;
}

ItemId firearmForItem(ItemId item)
{
    if (!item) return ItemNone;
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
    if (index < 0 || !specs[index].ammo || !inventoryAmount(weapon)) return false;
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
    point->rifleLoaded = magazines[Rifle];
}

void firearmRestore(const GameState *point)
{
    magazines[Handgun] = point->handgunLoaded;
    magazines[Shotgun] = point->shotgunLoaded;
    magazines[Rifle] = point->rifleLoaded;
    beamColor = gameBlasterUnlocked(point) ? BeamRed+point->completion.beam : BeamNone;
}

static void setPhase(FirearmPhase next)
{
    if (next != Firing) aimTicks = 0;
    firearmPhase = next;
    firearmAge = 0;
}

static void continueFire(unsigned index, bool held)
{
    const FirearmSpec *spec = &specs[index];
    FirearmPhase next = Recovering;
    if (held) {
        if (!spec->ammo || magazines[index]) next = Repeating;
        else if (inventoryAmount(spec->ammo)) next = Reloading;
        else if (spec->dryRepeatAge) next = Repeating;
    }
    setPhase(next);
}

bool firearmBlasterUnlocked(void) { return beamColor != BeamNone; }

// The beam starts on key 574 and stays visible between pulses.
const CombatFirearm *firearmBeam(void)
{
    if (!beamColor || firearmPhase == Lowered || firearmPhase == Raising || firearmPhase == Lowering)
        return NULL;
    return &attack;
}

bool firearmActive(void) { return firearmPhase != Lowered; }
void firearmInterrupt(void) { setPhase(Lowered); }

const CombatFirearm *firearmTick(bool aim, bool trigger)
{
    ItemId equipped = weaponEquipped();
    int index = firearmIndex(equipped);
    if (index < 0 || (index == Blaster && !beamColor)) return NULL;
    const FirearmSpec *spec = &specs[index];
    unsigned *magazine = &magazines[index];
    attack.beam = index == Blaster ? beamColor : BeamNone;
    bool fired = false;
    bool held = aim && trigger;
    ++firearmAge;
    if ((firearmPhase == Aiming || firearmPhase == Firing || firearmPhase == Repeating) &&
        aimTicks < 120) aimTicks++;
    switch (firearmPhase) {
    case Lowered:
        if (aim) {
            // The original aim-start transition tops up the loaded weapon.
            if (spec->ammo) firearmReload(equipped);
            setPhase(Raising);
        }
        break;
    case Raising:
        if (firearmAge >= spec->raiseAge) setPhase(aim ? Aiming : Lowering);
        break;
    case Aiming:
        if (!aim) setPhase(Lowering);
        else if (trigger && spec->ammo && !*magazine && inventoryAmount(spec->ammo)) setPhase(Reloading);
        else if (trigger) {
            emptyShot = spec->ammo && !*magazine;
            setPhase(Firing);
        }
        break;
    case Firing:
        if (firearmAge == spec->fireAge) {
            if (!emptyShot) {
                if (spec->ammo) --*magazine;
                fired = true;
            }
            weaponPlayEffect(emptyShot ? EmptyClick : Shot);
        }
        if (firearmAge >= (emptyShot ? spec->dryAge : held ? spec->holdAge : spec->releaseAge))
            continueFire(index, held && (!emptyShot || spec->dryRepeatAge));
        break;
    case Repeating:
        if (firearmAge == 2) {
            emptyShot = spec->ammo && !*magazine;
            if (!emptyShot) {
                if (spec->ammo) --*magazine;
                fired = true;
            }
            weaponPlayEffect(emptyShot ? EmptyClick : Shot);
        }
        if (firearmAge >= (emptyShot ? spec->dryRepeatAge : spec->repeatAge)) continueFire(index, held);
        break;
    case Recovering:
        if (firearmAge >= spec->recoverAge) setPhase(aim ? Aiming : Lowering);
        break;
    case Reloading:
        if (firearmAge == spec->reloadSoundAge) weaponPlayEffect(ReloadSound);
        if (firearmAge >= spec->reloadAge) {
            firearmReload(equipped);
            setPhase(aim ? Aiming : Lowering);
        }
        break;
    case Lowering:
        if (firearmAge >= spec->lowerAge) setPhase(Lowered);
        break;
    }
    if (!fired) return NULL;
    if (attack.pellets == 1) attack.aimTicks = aimTicks;
    return &attack;
}

static int clipFrame(unsigned clip, int age)
{
    WeaponClip c = profile.clips[clip];
    int start = c.rate > 0 ? c.start : c.end;
    int frame = start*4096 + age*c.rate*4096/60;
    if (frame < c.start*4096) return c.start*4096;
    if (frame > c.end*4096) return c.end*4096;
    return frame;
}

WeaponPose firearmPose(void)
{
    if (!firearmActive()) return (WeaponPose){0};
    const FirearmSpec *spec = &specs[firearmIndex(weaponEquipped())];
    int frame = profile.clips[Raise].end*4096, weight = 4096;
    switch (firearmPhase) {
    case Raising:
        frame = clipFrame(Raise, firearmAge);
        if (firearmAge < 4) weight = (int)(firearmAge+1)*1024;
        break;
    case Firing:
        if (firearmAge >= spec->shotLead) frame = clipFrame(Fire, firearmAge-spec->shotLead);
        break;
    case Repeating:
        frame = clipFrame(Repeat, firearmAge);
        break;
    case Recovering:
        frame = clipFrame(Recover, firearmAge);
        break;
    case Reloading:
        frame = clipFrame(Reload, firearmAge);
        break;
    case Lowering:
        frame = clipFrame(Lower, firearmAge);
        if (firearmAge > spec->lowerAge-6) weight = (int)(spec->lowerAge-firearmAge)*4096/6;
        break;
    default:
        break;
    }
    return weaponSample(frame, weight);
}
