// Check weapon clips and timing using privately generated retail assets.
#include "firearm.h"
#include "shotgun.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned GFX_PAL_FORMAT;
static unsigned sounds;
static bool testingLoops;
static unsigned loops, levels[3], loopStarts;
static unsigned kills, barriers;
static const char *directory;

void soundSetVolume(int channel, uint8_t volume)
{
    if (testingLoops) {
        assert(channel >= 0 && channel < 3 && (loops & (1u<<channel)));
        levels[channel] = volume;
    }
}
void soundSetPan(int channel, uint8_t pan) { (void)channel; (void)pan; }

void soundKill(int channel)
{
    if (testingLoops) {
        assert(channel >= 0 && channel < 3 && (loops & (1u<<channel)));
        loops &= ~(1u<<channel);
        return;
    }
    assert(channel == 0);
    kills++;
}

uint32_t getBatteryLevel(void)
{
    if (!testingLoops) assert(kills == ++barriers);
    return 0;
}

int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate, uint8_t volume, uint8_t pan,
              bool loop, uint16_t repeat)
{
    assert(pcm && bytes && rate && volume <= 127 && pan <= 127);
    if (testingLoops) {
        assert(loop && repeat);
        int channel = repeat == 28 ? 0 : repeat == 14 ? 2 : 1;
        if (channel == 1) assert(repeat == (weaponEquipped()==ItemChainsaw ? 6482 : 7098));
        assert(!(loops & (1u<<channel)));
        loops |= 1u<<channel;
        levels[channel] = volume;
        loopStarts++;
        return channel;
    }
    assert(!loop && !repeat);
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
            const CombatFirearm *shot = weaponTick(aim, shoot, false, 0).shot;
            assert(old == !!shot && sounds-soundsBefore == expectedSounds);
            if (shot) {
                CombatFirearm expected = shotgunFirearm;
                expected.blood = 2;
                assert(!memcmp(shot, &expected, sizeof *shot));
            }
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
        const CombatFirearm *shot = weaponTick(aim, trigger, false, 0).shot;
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

static void checkProfile(void)
{
    char path[256];
    snprintf(path, sizeof path, "%s/rifle.dat", directory);
    FILE *file = fopen(path, "rb");
    uint8_t profile[44];
    assert(file && !fseek(file, 32, SEEK_SET));
    assert(fread(profile, 1, sizeof profile, file)==sizeof profile && !fclose(file));
    for (unsigned length=0; length<=sizeof profile; length++) {
        file = tmpfile();
        assert(file && fwrite(profile, 1, length, file)==length);
        rewind(file);
        assert(firearmLoad(file, 642)==(length==sizeof profile));
        fclose(file);
    }
    static const unsigned offsets[] = {1, 5, 40, 42, 43};
    for (unsigned i=0; i<sizeof offsets/sizeof *offsets; i++) {
        uint8_t bad[sizeof profile];
        memcpy(bad, profile, sizeof bad);
        bad[offsets[i]]=255;
        file = tmpfile();
        assert(file && fwrite(bad, 1, sizeof bad, file)==sizeof bad);
        rewind(file);
        assert(!firearmLoad(file, 642));
        fclose(file);
    }
}

static void compareRifle(void)
{
    // USA 1.1, camera-wall fixture, R2 on 120..1089 and Cross on 180..1039.
    static const int events[] = {186,229,271,314,357,400,554,596};
    const GameState state = {.handgunLoaded=9, .shotgunLoaded=4, .rifleLoaded=2,
        .equippedWeapon=ItemHuntingRifle, .inventory={.slots={{ItemHuntingRifle,1},
            {ItemRifleShells,6}, {ItemHandgun,1}, {ItemShotgun,1}}}};
    inventoryRestore(&state.inventory);
    weaponRestore(&state);
    assert(weaponPrepare(directory) && !weaponVisible());
    assert(weaponStock(ItemRifleShells).canReload);
    unsigned shots = 0, clicks = 0;
    int reload = 0;
    for (int tick = 1; tick <= 1170; tick++) {
        unsigned before = sounds;
        const CombatFirearm *shot = weaponTick(tick>=120 && tick<1090, tick>=180 && tick<1040, false, 0).shot;
        WeaponPose pose = weaponPose();
        if (pose.first) {
            volatile int end = pose.first[0]+pose.next[155];
            (void)end;
        }
        if (tick == 150) {
            assert(weaponLocksWalking() && !weaponLocksMovement() && weaponVisible());
            assert(firearmLoaded(ItemHuntingRifle)==6 && inventoryAmount(ItemRifleShells)==2);
        }
        if (shot) {
            assert(shot->pellets==1 && shot->range==15*4096 && shot->spread==34 &&
                   shot->pelletDamage==350 && shot->blood==3 && shot->ringStep==4096);
            if (!shots) assert(shot->aimTicks==38);
            if (shots==1) assert(shot->aimTicks==2);
            assert(shots < sizeof events/sizeof *events && abs(tick-events[shots])<=2);
            shots++;
        }
        if (shots==6 && firearmLoaded(ItemHuntingRifle) && !reload) reload = tick;
        if (shots==8 && !shot) clicks += sounds-before;
    }
    assert(shots==8 && abs(reload-547)<=2 && clicks && !weaponActive() && !weaponVisible());
    assert(!weaponReload(ItemRifleShells) && inventoryAdd(ItemRifleShells, 3));
    assert(weaponReload(ItemRifleShells) && !weaponStock(ItemHuntingRifle).canReload);
    GameState saved = {0};
    weaponSave(&saved);
    assert(saved.handgunLoaded==9 && saved.shotgunLoaded==4 && saved.rifleLoaded==3);
    assert(weaponTick(true, false, false, 0).shot==NULL && weaponActive());
    assert(weaponToggleEquip(ItemHandgun) && weaponPrepare(directory) && !weaponActive());
    assert(weaponToggleEquip(ItemHuntingRifle) && weaponPrepare(directory));
    assert(weaponStock(ItemHuntingRifle).loaded==3);
    printf("Rifle matched %u events, reload at %d ticks and %u empty cues\n", shots, reload, clicks);
}

static void switchEquipment(void)
{
    unsigned stops = kills;
    assert(weaponEquipped() == ItemHandgun && weaponVisible());
    assert(!weaponToggleEquip(ItemHandgunBullets));
    assert(weaponToggleEquip(ItemShotgun));
    assert(kills == stops+1 && kills == barriers && !weaponVisible());
    assert(!weaponPrepare("missing") && !weaponTick(true, true, false, 0).shot);
    assert(weaponPrepare(directory) && !weaponVisible());
    for (int i = 0; i < 60; i++) weaponTick(true, true, false, 0);
    assert(weaponActive() && weaponVisible() && firearmLoaded(ItemShotgun) == 3);
    assert(!weaponCanFinish(true) && !weaponCanFinish(false));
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

// First active key in the private USA 1.1 tap, follow-up and held-input traces.
static void traceMelee(ItemId item, unsigned index)
{
    static const unsigned expected[][6] = {
        {199,217,329,379,429,479}, {209,243,359,435,511},
        {211,243,363,449}, {187,213,347,395,443,491}, {207,225,349,413,477}
    };
    unsigned attacks = 0;
    printf("Melee %u", item);
    for (unsigned tick = 120; tick < 590; tick++) {
        bool action = (tick >= 180 && tick < 184) || (tick >= 195 && tick < 214) ||
                      (tick >= 320 && tick < 480);
        const MeleeStrike *hit = weaponTick(tick < 530, action, false, 0).strike;
        if (!hit || !hit->start) continue;
        assert(!weaponCanFinish(true) && !hit->finisher);
        printf(" %u", tick);
        fflush(stdout);
        assert(attacks < 6 && abs((int)tick-(int)expected[index][attacks]) <= 2);
        attacks++;
    }
    assert((attacks == 6 || !expected[index][attacks]) && !weaponActive());
    puts("");
}

static void checkMelee(void)
{
    static const struct { ItemId item; unsigned tap, hold, follow; } cases[] = {
        {ItemKitchenKnife, 616, 581, 597}, {ItemSteelPipe, 644, 596, 619},
        {ItemHammer, 644, 596, 618}, {ItemKatana, 615, 587, 600}, {ItemAxe, 622, 585, 601}
    };
    for (unsigned i = 0; i < sizeof cases/sizeof *cases; i++) {
        ItemId item = cases[i].item;
        GameState save = {.equippedWeapon = item, .inventory = {.slots = {{item, 1}}}};
        inventoryRestore(&save.inventory);
        weaponRestore(&save);
        assert(weaponPrepare(directory) && weaponVisible() && !weaponActive());
        assert(!weaponStock(item).ammo && !weaponStock(item).canReload && !weaponReload(item));
        traceMelee(item, i);
        for (int mode = 0; mode < 4; mode++) {
            bool moving = mode == 3;
            for (int tick = 0; tick < 40; tick++) weaponTick(true, false, moving, 0);
            assert(weaponActive() && weaponLocksWalking() == (item == ItemHammer || item == ItemKatana));
            assert(weaponCanFinish(true));
            unsigned effects = sounds, starts = 0;
            int last = 0;
            for (int tick = 0; tick < 170; tick++) {
                bool hold = mode == 1 && tick < 12;
                bool combo = mode == 2 && tick >= 6 && starts < 2;
                WeaponAttack event = weaponTick(tick < 120, tick == 0 || hold || combo, moving, 0);
                assert(!event.shot);
                WeaponPose pose = weaponPose();
                if (pose.weight) {
                    assert(pose.weight > 0 && pose.weight <= 4096);
                    volatile int sample = pose.first[0]+pose.next[155];
                    (void)sample;
                }
                if (!event.strike) continue;
                const MeleeStrike *hit = event.strike;
                assert(weaponLocksMovement() == (!moving || (item != ItemAxe && item != ItemKitchenKnife)));
                assert(hit->frame/4096 >= hit->attack.first && hit->frame/4096 <= hit->attack.last);
                if (hit->start) {
                    int first = starts ? cases[i].follow : mode == 1 ? cases[i].hold : cases[i].tap;
                    assert(first == hit->attack.first);
                    starts++;
                } else assert(hit->frame > last);
                last = hit->frame;
            }
            assert(starts == (mode == 2 ? 2u : 1u) && sounds == effects+starts);
            assert(!weaponActive() && !weaponLocksMovement());
        }
        for (int tick = 0; tick < 36; tick++) weaponTick(true, true, false, 0);
        assert(weaponLocksMovement());
        weaponInterrupt();
        assert(!weaponActive() && !weaponPose().weight);
        GameState restored = {0};
        weaponSave(&restored);
        assert(restored.equippedWeapon == item);
    }
    puts("Five melee profiles passed tap, hold, follow-up, movement, interruption and restore checks");
}

static void checkBlaster(void)
{
    // First audible tick of each pulse in the USA 1.1 tap and hold fixture.
    static const int reference[] = {192,271,291,310,329,348,370,392};
    assert(!firearmForItem(ItemNone));
    for (int tier=-2; tier<3; tier++) {
        GameState state = {0};
        if (tier == -1) state.completion = (Completion){1,EndingGood,EndingGood,2};
        if (tier >= 0) state.completion = (Completion){1,EndingUfo,EndingUfo,tier};
        inventoryRestore(&state.inventory);
        weaponRestore(&state);
        weaponCheckUnlocks();
        weaponCheckUnlocks();
        if (tier < 0) {
            assert(!inventoryAmount(ItemHyperBlaster) && !weaponToggleEquip(ItemHyperBlaster));
            continue;
        }
        assert(inventoryAmount(ItemHyperBlaster)==1 && weaponToggleEquip(ItemHyperBlaster));
        assert(weaponPrepare(directory));
        WeaponStock stock = weaponStock(ItemHyperBlaster);
        assert(!stock.ammo && !stock.loaded && !stock.canReload && !weaponReload(ItemHyperBlaster));
        unsigned before = sounds, pulses = 0;
        for (int tick=1; tick<=490; tick++) {
            bool trigger = (tick>=180 && tick<186) || (tick>=260 && tick<400);
            WeaponAttack event = weaponTick(tick>=120 && tick<440, trigger, false, 0);
            const CombatFirearm *beam = weaponBeam();
            assert(!!beam == (tick>=141 && tick<440));
            if (beam) assert(beam->beam == (BeamColor)(BeamRed+tier));
            if (event.shot) {
                assert(beam == event.shot && pulses < sizeof reference/sizeof *reference);
                assert(abs(tick-reference[pulses])<=3);
                pulses++;
            }
            assert(sounds == before+pulses);
        }
        weaponSave(&state);
        assert(pulses==8 && inventoryAmount(ItemHyperBlaster)==1 && state.equippedWeapon==ItemHyperBlaster);
        assert(weaponToggleEquip(ItemHyperBlaster) && !weaponEquipped());
    }
    puts("Hyper Blaster unlock, 3 tiers, 24 pulses and beam timing passed");
}

static void checkMotor(ItemId item)
{
    GameState state = {.equippedWeapon=item, .inventory={.slots={{item,1}}}};
    inventoryRestore(&state.inventory);
    weaponRestore(&state);
    assert(weaponPrepare(directory));
    testingLoops = true;
    bool drill = item == ItemRockDrill;
    unsigned engine = drill ? 6 : 2;
    // First active samples in the USA 1.1 tap, hold and warm raise fixture.
    const int drillKeys[] = {268,373,417,462,692,737};
    const int sawKeys[] = {268,373,452,691};
    unsigned attacks = 0;
    int active = 0;
    for (int tick=1; tick<=840; tick++) {
        bool aim = (tick>=120 && tick<530) || (tick>=620 && tick<780);
        bool action = (tick>=260 && tick<264) || (tick>=360 && tick<480) || (tick>=680 && tick<735);
        WeaponAttack event = weaponTick(aim,action,false,0);
        if (!active && weaponPowered()) {
            active = tick;
            assert(abs(active-(drill ? 158 : 149)) <= 1);
        }
        if (event.strike && event.strike->start) {
            int first = event.strike->attack.first;
            if (first < 637) {
                assert(attacks < (drill ? 6u : 4u));
                assert(abs(tick-(drill ? drillKeys : sawKeys)[attacks]) <= 2);
                attacks++;
            }
            assert(event.strike->attack.damage==200 && event.strike->attack.slash);
        }
        if (tick == 230) {
            assert(loops == engine && weaponLocksWalking()==drill);
            weaponMotorContact();
            assert(loops == (engine|1) && levels[0]);
            weaponSilence();
            assert(!levels[0] && !levels[1] && (!drill || !levels[2]));
        }
        if (tick == 231) assert(levels[0] && levels[1] && (!drill || levels[2]));
        if (tick == 250) assert(loops == engine);
        if (tick == 600) assert(loops == engine && !weaponActive());
    }
    assert(attacks == (drill ? 6u : 4u));
    assert(active && !weaponActive() && weaponPowered());
    unsigned starts = loopStarts;
    for (int tick=841; tick<active+3600; tick++) {
        weaponTick(false,false,false,0);
        assert(weaponPowered());
    }
    weaponTick(false,false,false,0);
    assert(!weaponPowered() && loops==(drill ? 4u : 0));
    for (int i=0; i<32; i++) weaponTick(false,false,false,0);
    assert(!loops && starts == loopStarts);
    for (int walk=-1; walk<=1; walk++) {
        for (int i=0; i<90; i++) weaponTick(true,false,false,walk);
        const MeleeStrike *hit = NULL;
        for (int i=0; i<18; i++) {
            const MeleeStrike *s = weaponTick(true,true,false,walk).strike;
            if (s) hit = s;
        }
        assert(hit && hit->attack.first == (!drill || !walk ? 584 : walk>0 ? 598 : 612));
        weaponMotorContact();
        weaponInterrupt();
        assert(!loops && !weaponActive() && !weaponPowered());
    }
    for (int i=0; i<90; i++) weaponTick(true,false,false,0);
    weaponMotorContact();
    assert(weaponToggleEquip(item) && !loops && !weaponPowered());
    testingLoops = false;
    printf("Powered %d matched %u attacks, directions, expiry, interruption and loop cleanup\n",item,attacks);
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Usage: %s asset-directory handgun-trace.log old-asset-directory\n", argv[0]);
        return 2;
    }
    assert(shotgunLoad(argv[3]));
    directory = argv[1];
    checkProfile();
    compareShotgun();
    compareHandgun(argv[2]);
    switchEquipment();
    compareRifle();
    checkMelee();
    checkBlaster();
    checkMotor(ItemRockDrill);
    checkMotor(ItemChainsaw);
}
