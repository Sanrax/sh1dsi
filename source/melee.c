// SPDX-License-Identifier: GPL-3.0-only
// Player_UpperBodyUpdate and player_control.c attack input and hand transforms.
// Copyright (C) 2026 shdecompilations
#include "melee.h"

enum { Raise, Hold, Follow, Tap, Lower, WarmRaise, Spin, ClipCount };
enum { TapInput, HoldInput, FollowInput, InputCount };

typedef struct {
    WeaponModel model;
    uint16_t queueStart, queueEnd;
    int16_t direction[3]; // local hand direction at unit range, doubled for half steps
} MeleeSpec;

static const MeleeSpec specs[] = {
    [ItemKitchenKnife-ItemKitchenKnife] = {{"knife", 629, true}, 613, 619, {30,-300,75}},
    [ItemSteelPipe-ItemKitchenKnife] = {{"pipe", 659, true}, 642, 648, {30,-225,360}},
    [ItemRockDrill-ItemKitchenKnife] = {{"drill", 640, true}, 568, 568, {0,-90,360}},
    [ItemChainsaw-ItemKitchenKnife] = {{"csaw", 655, true}, 624, 630, {15,-135,495}},
    [ItemHammer-ItemKitchenKnife] = {{"hammer", 659, true}, 642, 648, {15,-210,315}},
    [ItemKatana-ItemKitchenKnife] = {{"katana", 625, true}, 612, 619, {15,-315,30}},
    [ItemAxe-ItemKitchenKnife] = {{"axe", 635, true}, 618, 625, {0,-705,390}}
};

typedef struct {
    uint16_t max;
    int16_t min;
    uint16_t damage, size[3], shock;
    uint8_t start, count, type, blood;
} Contact;
typedef struct {
    WeaponClip clips[WarmRaise];
    Contact contacts[InputCount];
    WeaponClip motor[2];
} Profile;
_Static_assert(sizeof(Profile) == 96, "melee asset layout");

static Profile profile;
static bool motorProfile;
static WeaponClip motion(unsigned index)
{
    return index < WarmRaise ? profile.clips[index] : profile.motor[index-WarmRaise];
}

static enum { Rest, Raising, Ready, Attacking, Lowering } phase;
static unsigned age, clip, held, endTicks;
static bool halfTick, pendingAction;
static int frame;
static bool queued, sounded, fullBody, lunged;
static MeleeStrike strike;

const WeaponModel *meleeModel(ItemId item)
{
    unsigned index = (unsigned)item-ItemKitchenKnife;
    if (index >= sizeof specs/sizeof *specs || !specs[index].model.asset) return NULL;
    return &specs[index].model;
}

bool meleeLoad(FILE *file, unsigned lastFrame)
{
    motorProfile = weaponEquipped() == ItemChainsaw || weaponEquipped() == ItemRockDrill;
    size_t bytes = motorProfile ? sizeof profile : sizeof profile-sizeof profile.motor;
    if (fread(&profile, bytes, 1, file) != 1) return false;
    for (unsigned i = 0; i < (motorProfile ? ClipCount : WarmRaise); i++) {
        WeaponClip c = motion(i);
        int rate = i == Lower ? -c.rate : c.rate;
        if (c.start < 568 || c.start >= c.end || c.end > lastFrame || rate <= 0 || rate > 60) return false;
    }
    static const unsigned clips[] = {Tap, Hold, Follow};
    for (unsigned i = 0; i < InputCount; i++) {
        Contact a = profile.contacts[i];
        WeaponClip c = profile.clips[clips[i]];
        if (!a.count || c.start+a.start+a.count > c.end || a.min < -4096 || a.min > a.max ||
            a.max > 8192 || a.shock > 8192 || !a.damage || a.damage > 1000 || a.blood > 6 ||
            a.size[0] > 4096 || a.size[1] > 4096 || a.size[2] > 4096 ||
            (a.type != 1 && a.type != 2)) return false;
    }
    return true;
}

void meleeInterrupt(void)
{
    phase = Rest;
    halfTick = pendingAction = false;
    held = 0;
}

bool meleeActive(void) { return phase != Rest || halfTick; }
bool meleeAttacking(void) { return phase == Attacking; }
bool meleeFullBody(void) { return phase == Attacking && fullBody; }

int meleeAttackSpeed(int speed, int dt)
{
    // Player_LowerBodyUpdate starts the katana step on key seven for
    // a hold, and at the start of a tap or combo.
    bool katana = weaponEquipped() == ItemKatana;
    if (katana && !lunged && (clip != Hold || frame >= (profile.clips[Hold].start+7)*4096)) {
        speed = 5*4096;
        lunged = true;
    }
    int brake = (katana ? 1092 : 1638)*dt/136;
    return speed > brake ? speed-brake : 0;
}

static void begin(unsigned next)
{
    clip = next;
    age = endTicks = 0;
    WeaponClip c = motion(clip);
    frame = (clip == Lower ? c.end : c.start)*4096;
    if (clip == Raise || clip == WarmRaise) phase = Raising;
    else if (clip == Lower) phase = Lowering;
    else {
        phase = clip == Spin ? Ready : Attacking;
        queued = sounded = lunged = false;
        const MeleeSpec *spec = &specs[weaponEquipped()-ItemKitchenKnife];
        bool drill = weaponEquipped() == ItemRockDrill;
        unsigned mode = drill || clip == Tap || clip == Spin ? TapInput : clip == Hold ? HoldInput : FollowInput;
        Contact a = profile.contacts[mode];
        if (weaponPowered()) {
            // Combat_AttackStartKeyframeGet and Combat_AttackKeyframeCountGet
            // extend contact over the powered cycle. Combat_HitApply's Q12
            // window check normally leaves just the 200-point powered term.
            a.start = 0;
            a.count = drill ? 13 : clip == Hold ? 15 : 18;
            a.damage = 200;
        }
        int first = c.start+a.start;
        strike.attack = (CombatMelee){a.min, a.max, a.damage, first, first+a.count,
                                      {a.size[0],a.size[1],a.size[2]}, a.type == 1, a.shock};
        strike.pipeTap = mode == TapInput && (weaponEquipped() == ItemSteelPipe || weaponEquipped() == ItemHammer);
        strike.blood = a.blood;
        for (int i = 0; i < 3; i++) strike.tip[i] = spec->direction[i]*a.max/8192;
    }
}

static const MeleeStrike *contact(void)
{
    if ((phase != Attacking && clip != Spin) || frame < strike.attack.first*4096 || frame >= (strike.attack.last+1)*4096)
        return NULL;
    strike.frame = frame;
    strike.start = !sounded;
    if (!sounded && !motorProfile) weaponPlayEffect(0);
    sounded = true;
    return &strike;
}

const MeleeStrike *meleeTick(bool ready, bool action, bool moving, int walk)
{
    // Match Player_UpperBodyUpdate at the original two-VBlank cadence.
    // Keep short presses between samples. Powered attacks blend out of
    // the spinning ready pose for two extra samples before a held strike.
    if (phase == Rest && !ready) {
        meleeInterrupt();
        return NULL;
    }
    pendingAction |= action;
    halfTick = !halfTick;
    if (halfTick) return NULL;
    unsigned threshold = motorProfile ? 6 : 4;
    bool tap = !pendingAction && held && held < threshold;
    held = !ready || !pendingAction ? 0 : held < threshold ? held+1 : threshold;
    pendingAction = false;
    if (phase == Rest) {
        if (ready) begin(weaponPowered() ? WarmRaise : Raise);
        return NULL;
    }
    if (phase != Ready) {
        WeaponClip c = motion(clip);
        if (clip == Tap && queued && frame >= specs[weaponEquipped()-ItemKitchenKnife].queueEnd*4096) {
            begin(Follow);
            return NULL;
        }
        // A blend precedes the active clip. The original follow-up blends
        // from the outgoing swing and already advances on its first sample.
        unsigned blend = motorProfile && clip == Raise ? 3 : 1;
        if (++age > blend || (clip == Follow && weaponEquipped() != ItemRockDrill)) frame += c.rate*136;
        if (motorProfile && clip == Raise && !weaponPowered()) {
            int startKey = weaponEquipped() == ItemRockDrill ? 9 : 5;
            if (frame >= (c.start+startKey)*4096) weaponStartMotor();
        }
        if (clip == Tap) {
            const MeleeSpec *spec = &specs[weaponEquipped()-ItemKitchenKnife];
            if (frame >= spec->queueStart*4096 && frame < spec->queueEnd*4096 && (tap || held == threshold))
                queued = true;
        }
        if (c.rate < 0 ? frame > c.start*4096 : frame < c.end*4096) return contact();
        if (phase == Lowering) {
            meleeInterrupt();
            return NULL;
        }
        frame = c.end*4096;
        // The last key lingers before a repeat, longer on the powered clips.
        if (phase == Attacking && endTicks++ < (motorProfile ? 4u : 2u)) return NULL;
        phase = Ready;
        if (weaponPowered()) begin(Spin);
        else frame = profile.clips[Raise].end*4096;
    }
    if (!ready) begin(Lower);
    else if (held == threshold || tap) {
        fullBody = !moving || (weaponEquipped() != ItemKitchenKnife && weaponEquipped() != ItemAxe);
        if (weaponEquipped() == ItemRockDrill) begin(walk > 0 ? Follow : walk < 0 ? Tap : Hold);
        else begin(tap ? Tap : Hold);
    } else if (clip == Spin) {
        if (!weaponPowered()) {
            clip = Raise;
            frame = profile.clips[Raise].end*4096;
            return NULL;
        }
        WeaponClip c = motion(Spin);
        frame += c.rate*136;
        if (frame >= c.end*4096) begin(Spin);
        return contact();
    }
    return NULL;
}

WeaponPose meleePose(void)
{
    if (phase == Rest) return (WeaponPose){0};
    int weight = 4096;
    if (phase == Raising) {
        unsigned blend = motorProfile && clip == Raise ? 4 : 2;
        if (age < blend) weight = (age+1)*4096/blend;
    }
    if (phase == Lowering) {
        int remaining = frame-profile.clips[Lower].start*4096;
        if (remaining < 4*4096) weight = remaining/4;
    }
    return weaponSample(frame, weight);
}
