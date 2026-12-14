// SPDX-License-Identifier: GPL-3.0-only
// Weapon animation and attack data from the USA 1.1 decompilation.
// Copyright (C) 2026 shdecompilations
#include <stddef.h>
#include "firearm.h"

enum { Handgun, Shotgun, FirearmCount };
enum { Shot, ReloadSound, EmptyClick };
typedef enum { Lowered, Raising, Aiming, Firing, Recovering, Reloading, Lowering, Repeating } FirearmPhase;
typedef struct {
    ItemId weapon, ammo;
    WeaponModel model;
    unsigned capacity;
    unsigned raiseAge, fireAge, holdAge, releaseAge, dryAge;
    unsigned repeatAge, dryRepeatAge, recoverAge, reloadSoundAge, reloadAge, lowerAge;
    int raiseRate, shotRate, reloadRate;
    CombatFirearm ballistics;
} FirearmSpec;

static const FirearmSpec specs[FirearmCount] = {
    [Handgun] = {
        .weapon = ItemHandgun, .ammo = ItemHandgunBullets, .capacity = HandgunCapacity,
        .model = {"handgun", 658, 6, true},
        .raiseAge = 20, .fireAge = 34, .holdAge = 62, .releaseAge = 62, .dryAge = 46,
        .repeatAge = 32, .dryRepeatAge = 14, .recoverAge = 22, .reloadSoundAge = 76,
        .reloadAge = 110, .lowerAge = 30, .raiseRate = 35, .shotRate = 25, .reloadRate = 30,
        .ballistics = {.range = 12*4096, .aimRange = 10*4096, .aimAngle = 569,
                       .muzzleY = -5440, .muzzleAhead = 768, .pellets = 1, .spread = 68, .pelletDamage = 100}
    },
    [Shotgun] = {
        .weapon = ItemShotgun, .ammo = ItemShotgunShells, .capacity = ShotgunCapacity,
        .model = {"shotgun", 641, 10, false},
        .raiseAge = 18, .fireAge = 36, .holdAge = 68, .releaseAge = 66, .dryAge = 48,
        .repeatAge = 34, .recoverAge = 18, .reloadSoundAge = 85, .reloadAge = 130, .lowerAge = 24,
        .raiseRate = 40, .shotRate = 22, .reloadRate = 17,
        .ballistics = {.range = 12*4096, .aimRange = 10*4096, .aimAngle = 569,
                       .muzzleY = -5440, .muzzleAhead = 768, .pellets = 12, .spread = 170,
                       .ringStep = 341, .ringAdvance = 5*341, .pelletDamage = 50}
    }
};

static unsigned magazines[FirearmCount];
static unsigned firearmAge;
static FirearmPhase firearmPhase;
static bool emptyShot;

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
    if (index >= 0) magazines[index] = specs[index].capacity;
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
}

void firearmRestore(const GameState *point)
{
    magazines[Handgun] = point->handgunLoaded;
    magazines[Shotgun] = point->shotgunLoaded;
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
void firearmInterrupt(void) { setPhase(Lowered); }

const CombatFirearm *firearmTick(bool aim, bool trigger)
{
    ItemId equipped = weaponEquipped();
    int index = firearmIndex(equipped);
    if (index < 0) return NULL;
    const FirearmSpec *spec = &specs[index];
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
            weaponPlayEffect(emptyShot ? EmptyClick : Shot);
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
    return fired ? &spec->ballistics : NULL;
}

WeaponPose firearmPose(void)
{
    if (!firearmActive()) return (WeaponPose){0};
    unsigned index = firearmIndex(weaponEquipped());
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
        if (frame > (int)spec->model.lastFrame*4096) frame = spec->model.lastFrame*4096;
        break;
    case Lowering:
        frame = 579*4096 - (int)firearmAge*spec->raiseRate*4096/60;
        if (frame < 570*4096) frame = 570*4096;
        if (firearmAge > spec->lowerAge-6) weight = (int)(spec->lowerAge-firearmAge)*4096/6;
        break;
    default:
        break;
    }
    return weaponSample(frame, weight);
}
