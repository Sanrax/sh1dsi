// SPDX-License-Identifier: GPL-3.0-only
// Weapon animation and attack data from the USA 1.1 decompilation.
// Copyright (C) 2026 shdecompilations
#include <stddef.h>
#include "firearm.h"

enum { Handgun, Shotgun, Rifle, Blaster, FirearmCount };
enum { Shot, ReloadSound, EmptyClick };
typedef enum { Lowered, Raising, Aiming, Firing, Recovering, Reloading, Lowering, Repeating,
               Acquiring, Switching, LockedFire } FirearmPhase;
typedef struct {
    ItemId weapon, ammo;
    uint8_t *magazine; // NULL for the Hyper Blaster.
    WeaponModel model;
    unsigned capacity;
    unsigned raiseAge, fireAge, holdAge, releaseAge, dryAge;
    unsigned repeatAge, dryRepeatAge, recoverAge, reloadSoundAge, reloadAge, lowerAge;
    unsigned shotLead; // ticks before entering the first attack clip
} FirearmSpec;

static const FirearmSpec specs[FirearmCount] = {
    [Handgun] = {
        .weapon = ItemHandgun, .ammo = ItemHandgunBullets, .capacity = HandgunCapacity,
        .magazine = &activeGame.handgunLoaded,
        .model = {"handgun", 658, true},
        .raiseAge = 20, .fireAge = 34, .holdAge = 62, .releaseAge = 62, .dryAge = 46,
        .repeatAge = 32, .dryRepeatAge = 14, .recoverAge = 22, .reloadSoundAge = 76,
        .reloadAge = 110, .lowerAge = 30
    },
    [Shotgun] = {
        .weapon = ItemShotgun, .ammo = ItemShotgunShells, .capacity = ShotgunCapacity,
        .magazine = &activeGame.shotgunLoaded,
        .model = {"shotgun", 641, false},
        .raiseAge = 18, .fireAge = 36, .holdAge = 68, .releaseAge = 66, .dryAge = 48,
        .repeatAge = 34, .recoverAge = 18, .reloadSoundAge = 85, .reloadAge = 130, .lowerAge = 24
    },
    [Rifle] = {
        .weapon = ItemHuntingRifle, .ammo = ItemRifleShells, .capacity = RifleCapacity,
        .magazine = &activeGame.rifleLoaded,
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
enum { Raise, Fire, Repeat, Recover, Reload, LowerClip, LockRaise, LockSwitch, ClipCount };
typedef struct {
    WeaponClip clips[ClipCount];
    uint16_t range, damage;
    uint8_t rays, error, ring, blood;
    uint16_t shock, reserved;
} Profile;
_Static_assert(sizeof(Profile) == 60, "firearm asset layout");
static Profile profile;
static CombatFirearm attack;

bool firearmLoad(FILE *file, unsigned lastFrame)
{
    if (fread(&profile, sizeof profile, 1, file) != 1) return false;
    for (unsigned i = 0; i < ClipCount; i++) {
        WeaponClip c = profile.clips[i];
        int rate = i == LowerClip || i == Recover ? -c.rate : c.rate;
        if (c.start < 568 || c.start > c.end || c.end > lastFrame || rate <= 0 || rate > 60) return false;
    }
    unsigned divisions = profile.ring & 15;
    if (profile.reserved || profile.shock > 4096 || !profile.range || !profile.damage || profile.damage > 1000 || !profile.rays ||
        profile.rays > 12 || profile.blood > 3 ||
        (profile.rays == 1 ? profile.ring != 0 : divisions != profile.rays)) return false;
    // D_800AFD1C[0] covers a full revolution for a single ray.
    int step = divisions ? 4096/divisions : 4096;
    attack = (CombatFirearm){
        .range = profile.range, .aimRange = 10*4096, .aimAngle = 569,
        .muzzleY = -5440, .muzzleAhead = 768, .pellets = profile.rays, .spread = profile.error,
        .ringStep = step, .ringAdvance = step*(profile.ring >> 4),
        .pelletDamage = profile.damage, .shock = profile.shock, .blood = profile.blood
    };
    return true;
}

static unsigned firearmAge, aimTicks;
static FirearmPhase firearmPhase;
static bool locked, switched, pendingShot;
static unsigned turnStep;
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
    if (index >= 0 && specs[index].ammo) *specs[index].magazine = specs[index].capacity;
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
    return index < 0 || !specs[index].magazine ? 0 : *specs[index].magazine;
}

bool firearmCanReload(ItemId weapon)
{
    int index = firearmIndex(weapon);
    return index >= 0 && specs[index].magazine && inventoryAmount(weapon) &&
           *specs[index].magazine < specs[index].capacity && inventoryAmount(specs[index].ammo);
}

bool firearmReload(ItemId weapon)
{
    int index = firearmIndex(weapon);
    if (index < 0 || !specs[index].ammo || !inventoryAmount(weapon)) return false;
    unsigned amount = specs[index].capacity - *specs[index].magazine;
    unsigned reserve = inventoryAmount(specs[index].ammo);
    if (amount > reserve) amount = reserve;
    if (!inventoryRemove(specs[index].ammo, amount)) return false;
    *specs[index].magazine += amount;
    return true;
}

void firearmRestore(void)
{
    beamColor = gameBlasterUnlocked(&activeGame) ? BeamRed+activeGame.completion.beam : BeamNone;
}

static void setPhase(FirearmPhase next)
{
    if (next != Firing && next != LockedFire) aimTicks = 0;
    if (next == Lowering || next == Lowered) locked = switched = pendingShot = false;
    if (next == Acquiring || next == Switching) turnStep = 0;
    firearmPhase = next;
    firearmAge = 0;
}

// HARRY_WEAPON_ANIM_INFOS uses a 100 fps transition before Unk29,
// Unk30 and Unk32. Control and animation advance on alternate field ticks.
enum { ControlTicks = 2 };

static unsigned lockDuration(void)
{
    WeaponClip c = profile.clips[firearmPhase == Acquiring ? LockRaise : LockSwitch];
    return ControlTicks + ControlTicks*(((c.end-c.start)*30+c.rate-1)/c.rate);
}

GunSearch firearmSearch(bool aim, bool trigger, int turn)
{
    if (firearmPhase == Lowered && aim) return GunRaise;
    if (firearmPhase == LockedFire && !firearmAge) return GunAttack;
    if (firearmPhase != Aiming || !aim) return GunNone;
    if (trigger) return GunTrigger;
    if (!locked) return GunNone;
    if (turn) return turn > 0 ? GunRight : GunLeft;
    return firearmAge % ControlTicks ? GunNone : GunTrack;
}

void firearmLock(GunSearch search, bool found, bool changed)
{
    locked = found;
    switched = found && changed;
    if (switched && (search == GunRight || search == GunLeft)) {
        pendingShot = false;
        setPhase(Switching);
    }
}

// Player_UpperBodyUpdate, AimStartTargetLock and AimTargetLockSwitch.
// Preserve the signed shift on a left turn and the original overshoot.
bool firearmTurning(int *yaw, int bearing, int dt)
{
    if (firearmPhase != Acquiring && firearmPhase != Switching) return false;
    if (bearing < 0 || firearmAge < ControlTicks) return true;
    int delta = ((bearing-*yaw+2048)&4095)-2048;
    int speed = (15+3*turnStep++)*dt;
    if (speed > 4095) speed = 4095;
    if ((delta > -128 && delta < 128) || firearmAge+ControlTicks >= lockDuration()) *yaw = bearing;
    else *yaw = (*yaw+((delta < 0 ? -speed : speed)>>4))&4095;
    return true;
}

static void continueFire(unsigned index, bool held)
{
    const FirearmSpec *spec = &specs[index];
    FirearmPhase next = Recovering;
    if (held) {
        if (!spec->ammo || *specs[index].magazine) next = Repeating;
        else if (inventoryAmount(spec->ammo)) next = Reloading;
        else if (spec->dryRepeatAge) next = Repeating;
    }
    setPhase(next);
}

bool firearmBlasterUnlocked(void) { return beamColor != BeamNone; }

// The beam starts on key 574 and stays visible between pulses.
const CombatFirearm *firearmBeam(void)
{
    if (!beamColor || firearmPhase == Lowered || firearmPhase == Raising ||
        firearmPhase == Acquiring || firearmPhase == Lowering)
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
    uint8_t *magazine = spec->magazine;
    attack.beam = index == Blaster ? beamColor : BeamNone;
    bool fired = false;
    bool held = aim && trigger;
    ++firearmAge;
    if ((firearmPhase == Aiming || firearmPhase == Firing || firearmPhase == Repeating || firearmPhase == LockedFire) &&
        aimTicks < 120) aimTicks++;
    switch (firearmPhase) {
    case Lowered:
        if (aim) {
            // The original aim-start transition tops up the loaded weapon.
            if (spec->ammo) firearmReload(equipped);
            setPhase(locked ? Acquiring : Raising);
        }
        break;
    case Acquiring:
    case Switching:
        if (firearmAge >= lockDuration()) {
            if (pendingShot) setPhase(LockedFire);
            else setPhase(aim ? Aiming : Lowering);
            pendingShot = false;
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
            pendingShot = switched;
            setPhase(switched ? Switching : locked ? LockedFire : Firing);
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
    case LockedFire:
    case Repeating:
        if (firearmAge == (firearmPhase == LockedFire ? 2*ControlTicks : ControlTicks)) {
            emptyShot = spec->ammo && !*magazine;
            if (!emptyShot) {
                if (spec->ammo) --*magazine;
                fired = true;
            }
            weaponPlayEffect(emptyShot ? EmptyClick : Shot);
        }
        if (firearmAge >= (emptyShot ? (spec->dryRepeatAge ? spec->dryRepeatAge : spec->dryAge) : spec->repeatAge)) {
            if (firearmPhase == LockedFire) setPhase(aim ? Aiming : Lowering);
            else continueFire(index, held);
        }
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
    attack.heavy = equipped == ItemShotgun || equipped == ItemHuntingRifle;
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
    int frame = profile.clips[locked ? LockRaise : Raise].end*4096, weight = 4096;
    switch (firearmPhase) {
    case Acquiring:
    case Switching:
        frame = clipFrame(firearmPhase == Acquiring ? LockRaise : LockSwitch,
                          firearmAge < ControlTicks ? 0 : firearmAge-ControlTicks);
        if (firearmPhase == Acquiring && firearmAge < ControlTicks) weight = (firearmAge+1)*2048;
        break;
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
    case LockedFire:
        if (firearmAge >= ControlTicks) frame = clipFrame(Repeat, firearmAge-ControlTicks);
        break;
    case Recovering:
        frame = clipFrame(Recover, firearmAge);
        break;
    case Reloading:
        frame = clipFrame(Reload, firearmAge);
        break;
    case Lowering:
        frame = clipFrame(LowerClip, firearmAge);
        if (firearmAge > spec->lowerAge-6) weight = (int)(spec->lowerAge-firearmAge)*4096/6;
        break;
    default:
        break;
    }
    return weaponSample(frame, weight);
}
