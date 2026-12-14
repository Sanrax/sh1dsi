// Check weapon clips and timing using privately generated retail assets.
#include "firearm.h"
#include "shotgun.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned GFX_PAL_FORMAT;
static unsigned sounds;
static unsigned kills, barriers;
static const char *directory;

void soundSetVolume(int channel, uint8_t volume) { (void)channel; (void)volume; }
void soundSetPan(int channel, uint8_t pan) { (void)channel; (void)pan; }

void soundKill(int channel)
{
    assert(channel == 0);
    kills++;
}

uint32_t getBatteryLevel(void)
{
    assert(kills == ++barriers);
    return 0;
}

int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate, uint8_t volume, uint8_t pan,
              bool loop, uint16_t repeat)
{
    assert(pcm && bytes && rate && volume <= 127 && pan <= 127 && !loop && !repeat);
    assert(format == 1);
    sounds++;
    return 0;
}

static void compareShotgun(void)
{
    const GameState state = {.shotgunLoaded = 5, .equippedWeapon = ItemShotgun,
                             .inventory = {.slots = {{ItemShotgun, 1}, {ItemShotgunShells, 12}}}};
    for (unsigned trial = 0; trial < 128; trial++) {
        shotgunRestore(&state);
        weaponRestore(&state);
        assert(weaponPrepare(directory));
        inventoryRestore(&state.inventory);
        unsigned seed = trial+1;
        bool aim = true, shoot = true;
        for (unsigned frame = 0; frame < 400; frame++) {
            seed = seed*1664525u+1013904223u;
            if (seed%47==0) aim = !aim;
            if (seed%19==0) shoot = !shoot;
            Inventory before = *inventoryCurrent();
            unsigned soundsBefore = sounds;
            bool old = shotgunTick(aim, shoot);
            unsigned expectedSounds = sounds-soundsBefore;
            Inventory after = *inventoryCurrent();
            inventoryRestore(&before);
            soundsBefore = sounds;
            const CombatFirearm *shot = weaponTick(aim, shoot);
            assert(old == !!shot && sounds-soundsBefore == expectedSounds);
            if (shot) assert(!memcmp(shot, &shotgunFirearm, sizeof *shot));
            assert(shotgunActive() == weaponActive());
            assert(firearmLoaded(ItemShotgun)==shotgunLoaded());
            assert(!memcmp(&after, inventoryCurrent(), sizeof after));
            ShotgunPose was = shotgunPose();
            WeaponPose now = weaponPose();
            assert(was.weight==now.weight && was.fraction==now.fraction);
            if (was.first) assert(!memcmp(was.first, now.first, 156) && !memcmp(was.next, now.next, 156));
        }
    }
    puts("Shotgun matched old fire events, samples and poses across 51,200 ticks");
}

static void compareHandgun(const char *trace)
{
    FILE *reference = fopen(trace, "r");
    assert(reference);
    unsigned referenceCount = 0, referenceShot = 0, referenceReload = 0, referenceMagazine = 2;
    char line[256];
    while (fgets(line, sizeof line, reference)) {
        unsigned frame, rounds, spare;
        if (sscanf(line, "hg %u %u %u", &frame, &rounds, &spare) != 3) continue;
        if (rounds < referenceMagazine) {
            if (!referenceCount) referenceShot = frame;
            referenceCount++;
        }
        if (!referenceMagazine && rounds && !spare) referenceReload = frame;
        referenceMagazine = rounds;
    }
    assert(!ferror(reference) && fclose(reference) == 0);
    assert(referenceCount == 20 && referenceShot && referenceReload);
    const GameState state = {.handgunLoaded = 2, .shotgunLoaded = 4, .equippedWeapon = ItemHandgun,
                             .inventory = {.slots = {{ItemHandgun, 1}, {ItemHandgunBullets, 18}, {ItemShotgun, 1}}}};
    weaponRestore(&state);
    assert(weaponPrepare(directory));
    inventoryRestore(&state.inventory);
    unsigned shots = 0, previous = 0;
    unsigned first = 0, reload = 0, emptySounds = 0;
    for (unsigned frame = 1; frame <= 1170; frame++) {
        unsigned before = sounds;
        bool aim = frame >= 120 && frame < 1090;
        bool trigger = frame >= 180 && frame < 1040;
        const CombatFirearm *shot = weaponTick(aim, trigger);
        if (frame == 121) assert(firearmLoaded(ItemHandgun)==15 && inventoryAmount(ItemHandgunBullets)==5);
        if (shot) {
            assert(shot->pellets==1 && shot->pelletDamage==100);
            if (!shots) first = frame;
            if (shots>=2 && shots<=14) assert(frame-previous==32);
            previous = frame;
            shots++;
        }
        if (shots==15 && firearmLoaded(ItemHandgun)==5 && !reload) reload = frame;
        if (shots==20 && !shot) emptySounds += sounds-before;
    }
    assert(shots == referenceCount && emptySounds >= 3);
    assert(abs((int)first-(int)referenceShot) <= 2 && abs((int)reload-(int)referenceReload) <= 2);
    assert(firearmLoaded(ItemShotgun)==4 && !inventoryAmount(ItemHandgunBullets) && !weaponActive());
    printf("Handgun fired %u times, first at %u, reload completed at %u, %u empty clicks\n", shots, first, reload, emptySounds);
}

static void switchEquipment(void)
{
    unsigned stops = kills;
    assert(weaponEquipped() == ItemHandgun && weaponVisible());
    assert(!weaponToggleEquip(ItemHandgunBullets));
    assert(weaponToggleEquip(ItemShotgun));
    assert(kills == stops+1 && kills == barriers && !weaponVisible());
    assert(!weaponPrepare("missing") && !weaponTick(true, true));
    assert(weaponPrepare(directory) && !weaponVisible());
    for (int i = 0; i < 60; i++) weaponTick(true, true);
    assert(weaponActive() && weaponVisible() && firearmLoaded(ItemShotgun) == 3);
    assert(weaponToggleEquip(ItemShotgun));
    assert(!weaponActive() && !weaponVisible() && !weaponEquipped());
    assert(kills == stops+2 && kills == barriers);
    assert(weaponToggleEquip(ItemHandgun) && weaponPrepare(directory));
    GameState saved = {0};
    weaponSave(&saved);
    assert(saved.equippedWeapon == ItemHandgun && !saved.handgunLoaded && saved.shotgunLoaded == 3);
    weaponCollect(ItemShotgun);
    assert(firearmLoaded(ItemShotgun) == 6);
    weaponRestore(&saved);
    assert(weaponPrepare(directory) && weaponVisible() && firearmLoaded(ItemShotgun) == 3);
    puts("Equipment swaps stopped owned samples, cleared actions and retained ammunition");
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s asset-directory handgun-trace.log\n", argv[0]);
        return 2;
    }
    assert(shotgunLoad(argv[1]));
    directory = argv[1];
    compareShotgun();
    compareHandgun(argv[2]);
    switchEquipment();
}
