// SPDX-License-Identifier: GPL-3.0-only
// Player_UpperBodyUpdate and player_control.c attack input and hand transforms.
// Copyright (C) 2026 shdecompilations
#include "melee.h"

enum { Raise, Hold, Follow, Tap, Lower, ClipCount };
enum { TapInput, HoldInput, FollowInput, InputCount };

typedef struct {
    WeaponModel model;
    uint16_t queueStart, queueEnd;
    int16_t direction[3]; // local hand direction at unit range, doubled for half steps
} MeleeSpec;

static const MeleeSpec specs[] = {
    [ItemKitchenKnife-ItemKitchenKnife] = {{"knife", 629, true}, 613, 619, {30,-300,75}},
    [ItemSteelPipe-ItemKitchenKnife] = {{"pipe", 659, true}, 642, 648, {30,-225,360}},
    [ItemHammer-ItemKitchenKnife] = {{"hammer", 659, true}, 642, 648, {15,-210,315}},
    [ItemKatana-ItemKitchenKnife] = {{"katana", 625, true}, 612, 619, {15,-315,30}},
    [ItemAxe-ItemKitchenKnife] = {{"axe", 635, true}, 618, 625, {0,-705,390}}
};

typedef struct { uint16_t start, end; int16_t rate; } Clip;
typedef struct {
    uint16_t max;
    int16_t min;
    uint16_t damage, size[3];
    uint8_t start, count, type, blood;
} Contact;
typedef struct { Clip clips[ClipCount]; Contact contacts[InputCount]; uint16_t pad; } Profile;
_Static_assert(sizeof(Profile) == 80, "melee asset layout");

static Profile profile;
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
    if (fread(&profile, sizeof profile, 1, file) != 1 || profile.pad) return false;
    for (unsigned i = 0; i < ClipCount; i++) {
        Clip c = profile.clips[i];
        int rate = i == Lower ? -c.rate : c.rate;
        if (c.start < 568 || c.start >= c.end || c.end > lastFrame || rate <= 0 || rate > 60) return false;
    }
    static const unsigned clips[] = {Tap, Hold, Follow};
    for (unsigned i = 0; i < InputCount; i++) {
        Contact a = profile.contacts[i];
        Clip c = profile.clips[clips[i]];
        if (!a.count || c.start+a.start+a.count > c.end || a.min < -4096 || a.min > a.max ||
            a.max > 8192 || !a.damage || a.damage > 1000 || a.blood > 6 ||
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
    Clip c = profile.clips[clip];
    frame = (clip == Lower ? c.end : c.start)*4096;
    if (clip == Raise) phase = Raising;
    else if (clip == Lower) phase = Lowering;
    else {
        phase = Attacking;
        queued = sounded = lunged = false;
        const MeleeSpec *spec = &specs[weaponEquipped()-ItemKitchenKnife];
        Contact a = profile.contacts[clip == Tap ? TapInput : clip == Hold ? HoldInput : FollowInput];
        int first = c.start+a.start;
        strike.attack = (CombatMelee){a.min, a.max, a.damage, first, first+a.count,
                                      {a.size[0],a.size[1],a.size[2]}, a.type == 1};
        strike.blood = a.blood;
        for (int i = 0; i < 3; i++) strike.tip[i] = spec->direction[i]*a.max/8192;
    }
}

static const MeleeStrike *contact(void)
{
    if (phase != Attacking || frame < strike.attack.first*4096 || frame >= (strike.attack.last+1)*4096)
        return NULL;
    strike.frame = frame;
    strike.start = !sounded;
    if (!sounded) weaponPlayEffect(0);
    sounded = true;
    return &strike;
}

const MeleeStrike *meleeTick(bool ready, bool action, bool moving)
{
    // Match Player_UpperBodyUpdate at the original two-VBlank cadence.
    // Keep short presses between samples. Four held samples select Hold.
    if (phase == Rest && !ready) {
        meleeInterrupt();
        return NULL;
    }
    pendingAction |= action;
    halfTick = !halfTick;
    if (halfTick) return NULL;
    bool tap = !pendingAction && held && held < 4;
    held = !ready || !pendingAction ? 0 : held < 4 ? held+1 : 4;
    pendingAction = false;
    if (phase == Rest) {
        if (ready) begin(Raise);
        return NULL;
    }
    if (phase != Ready) {
        Clip c = profile.clips[clip];
        if (clip == Tap && queued && frame >= specs[weaponEquipped()-ItemKitchenKnife].queueEnd*4096) {
            begin(Follow);
            return NULL;
        }
        // A blend precedes the active clip. The original follow-up blends
        // from the outgoing swing and already advances on its first sample.
        if (age++ || clip == Follow) frame += c.rate*136;
        if (clip == Tap) {
            const MeleeSpec *spec = &specs[weaponEquipped()-ItemKitchenKnife];
            if (frame >= spec->queueStart*4096 && frame < spec->queueEnd*4096 && (tap || held == 4))
                queued = true;
        }
        if (c.rate < 0 ? frame > c.start*4096 : frame < c.end*4096) return contact();
        if (phase == Lowering) {
            meleeInterrupt();
            return NULL;
        }
        frame = c.end*4096;
        // PS1 holds the last attack key for two more updates before a repeat.
        if (phase == Attacking && endTicks++ < 2) return NULL;
        phase = Ready;
        frame = profile.clips[Raise].end*4096;
    }
    if (!ready) begin(Lower);
    else if (held == 4 || tap) {
        fullBody = !moving || (weaponEquipped() != ItemKitchenKnife && weaponEquipped() != ItemAxe);
        begin(tap ? Tap : Hold);
    }
    return NULL;
}

WeaponPose meleePose(void)
{
    if (phase == Rest) return (WeaponPose){0};
    int weight = 4096;
    if (phase == Raising && age < 2) weight = (age+1)*2048;
    if (phase == Lowering) {
        int remaining = frame-profile.clips[Lower].start*4096;
        if (remaining < 4*4096) weight = remaining/4;
    }
    return weaponSample(frame, weight);
}
