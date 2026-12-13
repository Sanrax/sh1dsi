#include <fat.h>
#include <nds.h>
#include "audio.h"
#include "radio.h"
#include "particles.h"
#include <stdio.h>
#include <string.h>
#include "asset_manifest.h"
#include "piano.h"
#include "room_catalog.h"
#include "player.h"
#include "pickup.h"
#include "notebook.h"
#include "options.h"
#include "field_controls.h"
#include "statue.h"
#include "firearm.h"
#include "arena.h"
#include "room_picker.h"
#include "dahlia.h"
#include "enemy.h"
#include "vram_layout.h"
#include "game_over.h"
#include "game_menu.h"
#include "church_bell.h"
#include "field_event.h"
#include "inventory_ui.h"
#include "paper_map.h"
#include "map_layout.h"
#include "map_discovery.h"
#include "valve.h"

typedef struct {
    uint16_t palette[256];
    uint8_t pixels[256 * 192];
} Background;

static struct {
    char magic[4];
    PianoKeyboard keys;
    uint16_t cursor[16 * 16];
    Background images[2];
} assets;

_Static_assert(sizeof assets == 99860, "piano file layout");

static const int pickupSounds[] = {
    [PickupMove] = PromptMove, [PickupCancel] = PromptCancel, [PickupConfirm] = PromptConfirm,
    [PickupBoilerSwitch] = BoilerSwitchSound, [PickupBoilerStart] = BoilerStartSound
};
static unsigned schoolDirectoryFlags;
static const char *assetDir;

static FILE *openAsset(const char *name)
{
    char path[40];
    snprintf(path, sizeof path, "%s/%s.dat", assetDir, name);
    return fopen(path, "rb");
}

static FILE *openRoom(RoomId room)
{
    const char *name = roomAssetName(room);
    if (!name) return NULL;
    FILE *file = openAsset(name);
    if (file) setvbuf(file, NULL, _IOFBF, 16*1024);
    return file;
}

static bool loadPiano(void)
{
    // DSi SD and DLDI can mount independently. Try the launcher's drive first.
    bool mounted = fatInitDefault();
    bool cart = strcmp(fatGetDefaultDrive(), "fat:/") == 0;
    const char *sd = "sd:/sh1dsi/piano.dat", *fat = "fat:/sh1dsi/piano.dat";
    FILE *file = fopen(cart ? fat : sd, "rb");
    if (!file && (mounted || !cart)) {
        cart = !cart;
        file = fopen(cart ? fat : sd, "rb");
    }
    assetDir = cart ? "fat:/sh1dsi" : "sd:/sh1dsi";
    if (!file)
        return false;
    bool valid = fread(&assets, 1, sizeof assets, file) == sizeof assets &&
                 !memcmp(assets.magic, "SHPL", 4) &&
                 fgetc(file) == EOF && !ferror(file);
    fclose(file);
    return valid;
}

static void stop(const char *message)
{
    PrintConsole console;
    videoSetMode(MODE_0_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    consoleInit(&console, 0, BgType_Text4bpp, BgSize_T_256x256, 31, 0, true, true);
    puts(message);
    for (;;) swiWaitForVBlank();
}

static void loadRoomEnemies(RoomId room)
{
    enemyUnload();
    FILE *files[EnemyTextureSlots];
    unsigned count = 0;
    for (unsigned i = 0; i < EnemyTextureSlots; i++) {
        const char *name = roomEnemyAsset(room, i);
        if (!name) continue;
        FILE *file = openAsset(name);
        if (!file) {
            while (count) fclose(files[--count]);
            stop("Missing enemy encounter data.\nRun the asset converter.");
        }
        files[count++] = file;
    }
    if (!count) return;
    bool valid = enemyLoad(files, count, roomOverlay(room));
    while (count) fclose(files[--count]);
    if (!valid) stop("Invalid enemy encounter data.\nRun the asset converter.");
}

static void playChurchDoor(bool closing)
{
    fieldAudioPlay(closing ? HallClose : HallOpen);
}

static void playTowerSound(bool chime)
{
    fieldAudioPlay(chime ? TowerChime : InsertMedallion);
}

static void playDrainSound(void)
{
    fieldAudioPlay(DrainBallSound);
}

static int waterChannel = -1, boilerChannel = -1;

static void selectRoomAudio(RoomId room)
{
    FieldBank bank = roomAudioBank(room);
    if (!fieldAudioSelect(bank, openAsset)) stop("Missing or invalid field sound bank.");
    if (bank != FxRoof) waterChannel = -1;
    if (bank != FxBoiler) boilerChannel = -1;
}

static void playValveSound(ValveSound sound)
{
    if (sound == ValveCreak || sound == ValveClick) {
        fieldAudioPlay(sound == ValveCreak ? ValveCreakSound : ValveClickSound);
        return;
    }
    if (waterChannel >= 0) {
        audioStop(waterChannel);
        waterChannel = -1;
    }
    if (sound == ValveStartWater) waterChannel = fieldAudioLoop(ValveWaterSound, 0);
}

static void updateValveWater(void)
{
    static unsigned previous;
    if (waterChannel < 0) {
        previous = 0;
        return;
    }
    unsigned volume = roofValveVolume()*fieldAudioVolume(ValveWaterSound)/4096;
    if (volume != previous) audioSetVolume(waterChannel, volume);
    previous = volume;
}

static void playSlotSound(bool unlocked)
{
    fieldAudioPlay(unlocked ? CardUnlock : CardSlide);
}

static void updateBoilerHum(void)
{
    static unsigned previousVolume;
    unsigned volume = boilerVolume()*fieldAudioVolume(BoilerHum)/127;
    if (!volume) {
        if (boilerChannel >= 0) audioStop(boilerChannel);
        boilerChannel = -1;
    } else if (boilerChannel < 0) {
        boilerChannel = fieldAudioLoop(BoilerHum, volume);
    } else if (previousVolume != volume) {
        audioSetVolume(boilerChannel, volume);
    }
    previousVolume = volume;
}

static void loadSchoolDoor(bool classroom)
{
    static bool loaded[2];
    if (loaded[classroom]) return;
    FILE *file = openAsset(classroom ? "eastdoor" : "librarylock");
    if (!file) stop("Missing school door data.\nRun the asset converter.");
    loaded[classroom] = schoolDoorLoad(file, classroom) && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!loaded[classroom]) stop("Invalid school door data.");
}

static void loadGordonDoor(void)
{
    static bool loaded;
    if (loaded) return;
    FILE *file = openAsset("gordondoor");
    if (!file) stop("Missing Gordon door data.\nRun the asset converter.");
    loaded = gordonDoorLoad(file) && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!loaded) stop("Invalid Gordon door data.");
}

static bool doorKeyMessage(const DoorLock *lock)
{
    switch (lock->key) {
    case ItemLibraryReserveKey:
        loadSchoolDoor(false);
        return schoolDoorStart(LibraryKeyMessage, 0);
    case ItemClassroomKey:
        loadSchoolDoor(true);
        return schoolDoorStart(ClassroomKeyMessage, lock->flag);
    case ItemGordonKey:
        loadGordonDoor();
        return schoolDoorStart(GordonKeyMessage, lock->flag);
    default:
        return false;
    }
}

static bool useDoorKey(ItemId item)
{
    RoomExit exit = playerDestination(true);
    if (!exit.source || exit.source->lock.key != item || roomDoorUnlocked(&exit.source->lock) ||
        !doorKeyMessage(&exit.source->lock)) return false;
    fieldAudioPlay(UseKeySound);
    return true;
}

static bool doorBlocksExit(RoomExit exit, GameState *state, int *sound)
{
    const Door *door = exit.source;
    if (!door) return false;
    const DoorLock *lock = &door->lock;
    if ((lock->options & DoorClosesAfterGordon) && (schoolDoorFlags() & GordonDoorUnlocked)) {
        loadGordonDoor();
        schoolDoorStart(SchoolFinishedMessage, 0);
        return true;
    }
    bool unlocked = roomDoorUnlocked(lock);
    bool unlatch = lock->options & DoorUnlatchFromHere;
    bool hasKey = lock->key != ItemNone && inventoryAmount(lock->key);
    unsigned mark = roomDoorMark(door, exit.arrival, !unlocked && !unlatch && !hasKey);
    if (mark) gameSetEvent(state, mark, true);
    if (unlocked) return false;
    if ((lock->options & DoorOriginalLatch) && !arenaCleared()) {
        if (latchStart()) *sound = DoorUnlock;
    } else if (lock->kind == DoorLockWestHall) {
        if (westLatchStart(unlatch)) *sound = unlatch ? DoorUnlock : DoorLocked;
    } else if (hasKey) {
        if (doorKeyMessage(lock)) *sound = UseKeySound;
    } else if (!(lock->options & DoorSilentWhenLocked)) {
        loadSchoolDoor(lock->kind != DoorLockReserve);
        if (unlatch) {
            if (schoolDoorStart(DoorUnlatchedMessage, lock->flag)) *sound = DoorUnlock;
        } else if (schoolDoorStart(DoorLockedMessage, 0)) *sound = DoorLocked;
    }
    return true;
}

static bool useFieldItem(ItemId item, unsigned *fade)
{
    FieldInteraction interaction = fieldEventUse(assetDir, item, playTowerSound, useDoorKey);
    if (interaction.error) stop(interaction.error);
    *fade = interaction.fade;
    return interaction.handled;
}

static const struct { uint8_t open, close; } doorTones[RoomSoundCount] = {
    [RoomSoundDoor] = {DoorOpen, DoorClose},
    [RoomSoundHall] = {HallOpen, HallClose},
    [RoomSoundTower] = {TowerOpening},
    [RoomSoundLanding] = {LandingDoorOpen, LandingDoorClose},
    [RoomSoundAlley] = {AlleyGateOpen, AlleyGateClose},
    [RoomSoundSideHall] = {SideHallOpen, SideHallClose},
    [RoomSoundOtherworld] = {OtherworldDoorOpen, OtherworldDoorClose},
    [RoomSoundRoof] = {RoofDoorOpen, RoofDoorClose},
    [RoomSoundBoiler] = {BoilerDoorOpen, BoilerDoorClose},
};

static GameState priorArenaAmmo;
static bool inspectorAmmo;

static void changeRoom(RoomExit exit, RoomId from, bool picked)
{
    paperMapClose();
    radioSilence();
    RoomId previous = roomCurrent(), next = exit.room;
    unsigned leavingFeatures = roomFeatures(previous), enteringFeatures = roomFeatures(next);
    FILE *file = openRoom(next);
    if (!file) stop("Missing room data.\nRun the asset converter.");
    fieldEventLeaveRoom(previous);
    if (doorTones[exit.soundPair].open) fieldAudioPlay(doorTones[exit.soundPair].open);
    uint32_t start = systemCounterGetTicks();
    // Let the last geometry submission retire before remapping texture VRAM.
    setBrightness(1, -16);
    bgHide(0);
    swiWaitForVBlank();
    selectRoomAudio(next);
    int x = exit.arrival ? exit.arrival->x : 0, z = exit.arrival ? exit.arrival->z : 0;
    if (picked && roomStorage(next) != RoomFlat) {
        if (next == SchoolStreet && from == SchoolStreet) {
            x = -746152;
            z = -597597;
        } else {
            for (unsigned i = 0; i < roomDoorCount; i++) {
                if (roomDoor(i)->room != from || roomDoorArrival(i)->room != next) continue;
                x = roomDoorArrival(i)->x;
                z = roomDoorArrival(i)->z;
                break;
            }
        }
    }
    bool ok = roomLoad(file, next, x, z);
    if (!ok) {
        setBrightness(1, 0);
        stop("Invalid room data.");
    }
    const char *error = fieldEventPrepareArrival(previous, next, assetDir, openAsset);
    if (error) stop(error);
    if ((leavingFeatures & RoomFeatureArena) && next != previous && inspectorAmmo) {
        pickupRestoreSupplies(priorArenaAmmo.schoolFlags);
        inventoryRestore(&priorArenaAmmo.inventory);
        firearmRestore(&priorArenaAmmo);
        inspectorAmmo = false;
    }
    if (picked) {
        if (!playerSelectRoom(from)) stop("Room inspector entry is missing.");
    } else {
        playerEnterRoom(from, exit);
    }
    loadRoomEnemies(next);
    if ((enteringFeatures & RoomFeatureArena) && picked) {
        if (!inspectorAmmo) {
            priorArenaAmmo.schoolFlags = pickupSupplyFlags();
            priorArenaAmmo.inventory = *inventoryCurrent();
            firearmSave(&priorArenaAmmo);
            inspectorAmmo = true;
        }
        pickupRestoreSupplies(priorArenaAmmo.schoolFlags | ShotgunTaken);
        inventoryRestore(&priorArenaAmmo.inventory);
        if (!inventoryAmount(ItemShotgun)) inventoryAdd(ItemShotgun, 1);
        unsigned reserve = inventoryAmount(ItemShotgunShells);
        if (reserve < 2*ShotgunCapacity)
            inventoryAdd(ItemShotgunShells, 2*ShotgunCapacity-reserve);
        GameState arenaAmmo = priorArenaAmmo;
        arenaAmmo.equippedWeapon = ItemShotgun;
        arenaAmmo.shotgunLoaded = ShotgunCapacity;
        firearmRestore(&arenaAmmo);
    }
    error = fieldEventBeginArrival(from, next, assetDir, openAsset, picked);
    if (error) stop(error);
    updateBoilerHum();
    // GameBoot_InGameStartup step 11 keeps the load screen for at least
    // one second, including time already spent on disc or card reads.
    if (!roomKeepsOverlay(previous, next))
        while ((uint32_t)(systemCounterGetTicks()-start) < systemCounterUsecsToTicks(1000000))
            swiWaitForVBlank();
    if (doorTones[exit.soundPair].close) fieldAudioPlay(doorTones[exit.soundPair].close);
    error = fieldEventStartRoom(next, true, openAsset);
    if (error) stop(error);
}

static void finishArena(void)
{
    changeRoom((RoomExit){.room = BoilerRoom}, SplitHeadArena, false);
    const char *error = fieldEventStartBoilerReturn(openAsset);
    if (error) stop(error);
}

static bool startSchool(Piano *piano, Medallion *medal, GameState *point, LaunchAction launch)
{
    *piano = (Piano){0};
    *medal = (Medallion){0};
    if (launch == LaunchFailed) stop("Missing or invalid menu data.");
    FILE *roomFile = openRoom(MusicRoom);
    if (!roomFile) return false;
    bool saved = launch == LaunchSaved;
    if (!saved) {
        // The current start is after the radio pickup in MAP0_S01.
        point->inventory.slots[0] = (ItemStack){ItemPocketRadio, 1};
        point->inventory.slots[1] = (ItemStack){ItemFlashlight, 1};
        point->itemToggles = RadioOn;
        // Assume the Old Town and school map pickups before this entry point.
        mapCollect(point, PaperTown);
        mapCollect(point, PaperGround);
        gameSetEvent(point, MarkSchoolCircle, true);
        gameSetEvent(point, MarkSchoolCheck, true);
    }
    gameStateRestore(point);
    if (firearmEquipped() == ItemHandgun && !firearmLoad(assetDir, ItemHandgun))
        stop("Missing or invalid handgun.dat.\nRun the asset converter.");
    bool ok = saved ? roomLoadShared(roomFile) : roomLoad(roomFile, MusicRoom, 0, 0);
    if (saved) fclose(roomFile);
    if (!ok) stop("Invalid music room data");
    if (saved) {
        FILE *file = openRoom(point->room);
        if (!file) stop("Missing saved room data.");
        ok = roomLoad(file, point->room, point->x, point->z);
        if (!ok) stop("Invalid saved room data.");
        piano->solved = (point->flags & PianoSolved) != 0;
        medal->phase = piano->solved ? MedalFinished : MedalHanging;
    }
    selectRoomAudio(roomCurrent());
    playerStartSchool(saved ? point : NULL);
    loadRoomEnemies(roomCurrent());
    schoolDirectoryFlags = point->schoolFlags & GordonAddressMarked;
    lightingReset(!(point->itemToggles & FlashlightOff));
    if (saved) {
        const char *error = fieldEventStartRoom(point->room, false, openAsset);
        if (error) stop(error);
    }
    return true;
}

int main(void)
{
    lcdMainOnTop();
    videoSetModeSub(MODE_0_2D);
    setBrightness(2, -16);
    if (!isDSiMode())
        stop("DSi mode required");
    if (!loadPiano())
        stop("Silent Hill\nMissing or invalid game data.\nInstall /sh1dsi/piano.dat");
    char failedAsset[AssetNameBytes];
    if (!assetManifestCheck(assetDir, failedAsset)) {
        char message[100];
        snprintf(message, sizeof message, "Game data needs updating.\nCheck %s.\nRun the asset converter.", failedAsset);
        stop(message);
    }
    if (!fieldAudioInit(openAsset)) stop("Missing or invalid common sound bank.");
    FILE *radio = openAsset("radio");
    if (!radio || !radioLoad(radio)) stop("Missing or invalid radio.dat.");
    fclose(radio);
    FILE *environment = openAsset("environment");
    if (!environment || !environmentLoad(environment)) stop("Missing or invalid environment.dat.");
    fclose(environment);
    FILE *cameras = openAsset("camera");
    if (!cameras) stop("Missing camera data.\nRun the asset converter.");
    bool validCameras = playerLoadCameraRoads(cameras);
    fclose(cameras);
    if (!validCameras) stop("Invalid camera data.\nRun the asset converter.");
    FILE *transitions = openAsset("transitions");
    if (!transitions) stop("Missing transition data.\nRun the asset converter.");
    bool validTransitions = roomLoadTransitions(transitions);
    fclose(transitions);
    if (!validTransitions) stop("Invalid transition data.\nRun the asset converter.");
    FILE *interactions = openAsset("interactions");
    if (!interactions) stop("Missing interaction data.\nRun the asset converter.");
    bool validInteractions = fieldEventLoadInteractions(interactions);
    fclose(interactions);
    if (!validInteractions) stop("Invalid interaction data.\nRun the asset converter.");
    FILE *movement = openAsset("movement");
    if (movement) {
        bool valid = playerLoadMovement(movement);
        fclose(movement);
        if (!valid) stop("Invalid movement data.\nRun the asset converter.");
    }

    videoSetMode(MODE_5_3D);
    glInit();
    FILE *particles = openAsset("particles");
    if (!particles || !uploadEffectTexture(particles)) stop("Missing or invalid particles.dat.");
    fclose(particles);
    bgHide(0);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankF(VRAM_F_MAIN_SPRITE);
    int bg = bgInit(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    bgSetPriority(0, 1);
    bgSetPriority(bg, 0);
    oamInit(&oamMain, SpriteMapping_Bmp_1D_128, false);
    u16 *sprite = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_Bmp);
    if (!sprite)
        stop("Cursor allocation failed");
    memcpy(sprite, assets.cursor, sizeof assets.cursor);
    oamSet(&oamMain, 0, 0, 0, 0, 15, SpriteSize_16x16, SpriteColorFormat_Bmp,
           sprite, -1, false, true, false, false, false);

    soundEnable();
    optionsLoad(assetDir);
    Piano piano = {0};
    Medallion medal = {0};
    GameState point = {0};
    gameStateInit(&point);
    bool hasRoom = startSchool(&piano, &medal, &point, LaunchNew);
    FILE *jammed = openAsset("jammeddoors");
    if (jammed) {
        bool valid = playerLoadJammedDoors(jammed) && jammedDoorMessageLoad(jammed);
        fclose(jammed);
        if (!valid) stop("Invalid jammed door data.");
    }
    bool inRoom = hasRoom;
    int previousImage = -1;
    bool enteringRoom = false;
    bool showPicker = hasRoom;
    bool followMap = false;
    bool returnToTitle = false;
    unsigned inspectionFade = 0, inspectionFadeLength = 0;
    systemCounterSetup();
    uint32_t previousTime = systemCounterGetTicks(), debt = 0, pressed = 0;
    unsigned suppress = 0;
    // MAP1_S01 keyboard updates once per NTSC-U VBlank in the PS1 reference.
    const unsigned stepUs = 16683;
    const uint32_t step = systemCounterUsecsToTicks(stepUs);
    for (;;) {
        swiWaitForVBlank();
        const unsigned abandon = KEY_L | KEY_R | KEY_X;
        bool testAbandon = (keysHeld() & abandon) == abandon && fieldEventActive();
        if (returnToTitle || playerGameOverReady() || testAbandon) {
            GameState before = {0}, after = {0};
            if (testAbandon) gameStateCapture(&before, piano.solved, 0);
            followMap = false;
            paperMapClose();
            inventoryUiHide();
            fieldEventAbandon(bg);
            if (testAbandon) {
                gameStateCapture(&after, piano.solved, 0);
                if (fieldEventActive() || memcmp(&before, &after, sizeof before))
                    stop("Abandoning the event left a lock or changed saved state.");
            }
            enemyUnload();
            radioSilence();
            fieldAudioReset();
            churchBellUnloadAudio();
            roomStreamRelease();
            waterChannel = boilerChannel = -1;
            if (!returnToTitle && !gameOver(assetDir)) stop("Missing or invalid gameover.dat.\nRun the asset converter.");
            returnToTitle = false;
            inspectorAmmo = false;
            LaunchAction launch = titleMenu(assetDir, bg, false, &point);
            inRoom = hasRoom = startSchool(&piano, &medal, &point, launch);
            showPicker = hasRoom && !point.saves;
            previousImage = -1;
            inspectionFade = 0;
            enteringRoom = false;
            previousTime = systemCounterGetTicks();
            debt = pressed = 0;
            continue;
        }
        if (enteringRoom) {
            setBrightness(1, 0);
            enteringRoom = false;
        } else if (inspectionFade) {
            setBrightness(1, -(int)(16*--inspectionFade/inspectionFadeLength));
        }
        scanKeys();
        const Settings *controls = optionsCurrent();
        unsigned down = fieldKeys(keysDown(), controls);
        pressed |= down;
        suppress &= keysHeld();
        unsigned held = fieldKeys(keysHeld() & ~suppress, controls);
        bool inventoryAvailable = inRoom && !enteringRoom && !inspectionFade && !pickupActive() && !statueActive() &&
                                  !fieldEventActive() && playerHealth() > 0 &&
                                  (medal.phase == MedalHanging || medal.phase == MedalFinished);
        bool pickerShortcut = (keysHeld() & (KEY_L|KEY_R)) == (KEY_L|KEY_R) && (down & KEY_START);
        if (showPicker || (pickerShortcut && inventoryAvailable && !inventoryUiActive())) {
            followMap = false;
            paperMapClose();
            inventoryUiHide();
            RoomSelection selected;
            if (roomPicker(roomCurrent(), &selected)) {
                inspectionFade = 0;
                if (selected.room == ChemistryLab && !statueOpened() && !inventoryAmount(ItemChemical))
                    inventoryAdd(ItemChemical, 1);
                if (selected.room == BoilerRoom) {
                    bool restored = selected.from == SplitHeadArena;
                    arenaRestore(restored);
                    pickupRestoreGordonKey(false);
                    schoolDirectoryFlags = 0;
                    if (restored) lightingEnableFlashlight();
                    else {
                        churchBellRestore(false);
                        schoolDoorRestore(schoolDoorFlags() & ~(RestoredDoorFlags | GordonDoorUnlocked));
                    }
                } else if (selected.room == SchoolLobby) {
                    arenaRestore(true);
                    unsigned flags = schoolDoorFlags() & ~(SchoolExitWestLatch | SchoolExitEastLatch);
                    schoolDoorRestore(flags | RestoredLobbyLatch);
                } else if (selected.room == SchoolStreet) {
                    arenaRestore(true);
                    churchBellRestore(true);
                    schoolDoorRestore(schoolDoorFlags() | SchoolExitWestLatch);
                } else if (selected.room == GordonYard || selected.room == GordonHouse) {
                    arenaRestore(true);
                    churchBellRestore(true);
                    pickupRestoreGordonKey(true);
                    unsigned flags = schoolDoorFlags() & ~GordonDoorUnlocked;
                    if (selected.room == GordonHouse) flags |= GordonDoorUnlocked;
                    else if (!inventoryAmount(ItemGordonKey)) inventoryAdd(ItemGordonKey, 1);
                    schoolDoorRestore(flags);
                } else if (selected.room == BalkanChurch) {
                    arenaRestore(true);
                    churchBellRestore(true);
                    pickupRestoreGordonKey(true);
                    schoolDoorRestore(schoolDoorFlags() | GordonDoorUnlocked);
                    // The same-room entry replays the dialogue with fresh altar items.
                    bool replay = selected.from == BalkanChurch;
                    fieldEventRestoreChurch(ChurchFilmSeen | (replay ? 0 : DahliaSeen));
                    if (replay) pickupRestoreChurch(0);
                    selected.from = SchoolStreet;
                } else if (selected.room == BridgeControl) {
                    arenaRestore(true);
                    churchBellRestore(true);
                    fieldEventRestoreChurch(ChurchFilmSeen | DahliaSeen);
                    pickupRestoreChurch(pickupChurchFlags() | DrawbridgeKeyTaken);
                    if (!inventoryAmount(ItemDrawbridgeKey)) inventoryAdd(ItemDrawbridgeKey, 1);
                } else if (selected.room == FirstFloor && selected.from == BasementStair) {
                    arenaRestore(true);
                    churchBellRestore(false);
                }
                changeRoom((RoomExit){.room = selected.room}, selected.from, true);
                enteringRoom = !churchBellActive() && !dahliaActive();
                previousImage = -1;
            }
            showPicker = false;
            previousTime = systemCounterGetTicks();
            pressed = debt = 0;
            continue;
        }
        bool inventoryWasOpen = inventoryUiActive();
        if (inventoryAvailable && !inventoryWasOpen && (down & KEY_START)) {
            followMap = false;
            paperMapClose();
            inventoryUiResult(NULL, true);
            down = pressed = 0;
        }
        if (paperMapActive()) {
            if (!inRoom || fieldEventActive() || statueActive() || pickupActive()) {
                // Suspend for modal field events. Reopen on the current floor.
                paperMapClose();
            } else {
                MapResult action = inventoryAvailable ? paperMapInput(down) : MapLive;
                if (action == MapLive) paperMapTrack(&point);
                else {
                    paperMapClose();
                    followMap = false;
                    if (action == MapStatus) inventoryUiResult(NULL, true);
                    down = action == MapBack ? KEY_X : 0;
                    pressed = 0;
                }
            }
        }
        InventoryView inventoryView = {
            .dir = assetDir, .flashlightOn = lightingEnabled(), .flashlightAllowed = lightingAllowsFlashlight(),
            .items = inventoryCurrent(), .healthPercent = playerHealth()/4096,
            .equippedWeapon = firearmEquipped(), .radioOn = radioEnabled(),
        };
        bool resumeMap = followMap && !paperMapActive() && inventoryAvailable;
        InventoryIntent intent = {0};
        if (!followMap) intent = inventoryUiUpdate(&inventoryView, down, inventoryAvailable);
        if (intent.action == InventoryFailed) stop("Invalid inventory data.");
        if (intent.action == InventoryMap || resumeMap) {
            inventoryUiHide();
            radioSilence();
            gameStateCapture(&point, piano.solved, schoolDirectoryFlags);
            FILE *map = openAsset("papermap");
            MapResult result = paperMapShow(map, assetDir, &point, resumeMap);
            followMap = result == MapLive;
            if (map) fclose(map);
            if (result == MapFailed) stop("Invalid paper map data.\nRun the asset converter.");
            if (result == MapStatus || (inventoryWasOpen && result == MapBack))
                inventoryUiResult(NULL, true);
            previousTime = systemCounterGetTicks();
            if (!resumeMap) suppress = keysHeld();
            debt = pressed = 0;
            continue;
        }
        if (inventoryWasOpen || inventoryUiActive()) {
            radioSilence();
            if (intent.action == InventoryOptions) {
                OptionsResult result = optionsMenu(assetDir, true);
                if (result == OptionsFailed) stop("Invalid options menu data.");
                returnToTitle = result == OptionsTitle;
            } else if (intent.action == InventoryTurnOn || intent.action == InventoryTurnOff) {
                bool on = intent.action == InventoryTurnOn;
                if (intent.item == ItemFlashlight) {
                    lightingTick(on != lightingEnabled());
                    inventoryUiResult(on ? "Flashlight on." : "Flashlight off.", false);
                } else {
                    radioSetEnabled(on);
                    inventoryUiResult(on ? "Radio on." : "Radio off.", false);
                }
            } else if (intent.action == InventoryUse && inventoryItemKind(intent.item) == ItemKey) {
                unsigned fade;
                inventoryUiHide();
                if (!playerCombatLocked() && !firearmActive() && useFieldItem(intent.item, &fade)) {
                    inspectionFadeLength = inspectionFade = fade;
                    previousImage = -1;
                } else inventoryUiResult("Can't use it here.", true);
            } else if (intent.action == InventoryUse && playerUseMedicine(intent.item)) {
                inventoryUiResult("Used.", false);
            } else if (intent.action == InventoryEquip && firearmToggleEquip(intent.item)) {
                if (firearmEquipped() == ItemHandgun && !firearmLoad(assetDir, ItemHandgun))
                    stop("Missing or invalid handgun.dat.\nRun the asset converter.");
                inventoryUiResult(firearmEquipped() ? "Equipped." : "Unequipped.", false);
            } else if (intent.action == InventoryReload && firearmReload(firearmForItem(intent.item))) {
                inventoryUiResult("Reloaded.", false);
            }
            previousTime = systemCounterGetTicks();
            suppress = keysHeld();
            pressed = debt = 0;
            continue;
        }
        uint32_t now = systemCounterGetTicks();
        uint32_t elapsed = now - previousTime;
        previousTime = now;
        debt += elapsed > 4 * step ? 4 * step : elapsed;
        bool roomChanged = false;
        while (debt >= step) {
            int sound = -1;
            if (point.ticks != UINT32_MAX) point.ticks++;
            if (inRoom) roomChanged |= particlesTick();
            if (inRoom && lightingAllowsFlashlight())
                roomChanged |= lightingTick((pressed & KEY_Y) && !pickupActive() && !fieldEventLocksFlashlight());
            static const FieldEventSounds sounds = {playChurchDoor, playDrainSound, playValveSound, playSlotSound};
            FieldEventResult event;
            if (inRoom && fieldEventTick(pressed, point.ticks, &sounds, &event)) {
                radioSilence();
                if (event.audioError) stop("Could not read church dialogue audio.");
                if (event.destination != roomCurrent()) {
                    changeRoom((RoomExit){.room = event.destination}, roomCurrent(), false);
                    enteringRoom = event.revealRoom;
                }
                if (event.arenaVictory) {
                    finishArena();
                    event.changed = event.resetClock = true;
                }
                if (event.fade) inspectionFadeLength = inspectionFade = event.fade;
                if (event.blackout) setBrightness(1, -16);
                if (event.clearOverlay) bgHide(bg);
                if (event.resetClock) {
                    previousTime = systemCounterGetTicks();
                    debt = step;
                }
                roomChanged |= event.changed;
            } else if (inRoom) {
                if (roomCurrent() == SplitHeadArena) arenaTick(false);
                MedalPhase phase = medal.phase;
                roomChanged |= medallionTick(&medal, pressed & KEY_START);
                PlayerMoveInput move = {0};
                bool wasActive = pickupActive() || statueActive();
                bool playerFree = !wasActive && !playerCombatLocked() &&
                                  (medal.phase == MedalHanging || medal.phase == MedalFinished);
                ItemId weapon = firearmEquipped();
                bool aim = firearmReadyInput(playerFree && weapon, controls->weaponSwitch,
                                             held & KEY_R, pressed & KEY_R);
                bool combat = aim || firearmActive();
                if (combat) {
                    if (aim && !firearmActive() && !firearmLoad(assetDir, weapon))
                        stop("Invalid firearm data.\nRun the asset converter.");
                    const CombatFirearm *shot = firearmTick(aim, (pressed | held) & KEY_A);
                    if (shot) playerFireWeapon(shot);
                }
                if (playerFree) {
                    int lateral = !!(held & KEY_RIGHT) - !!(held & KEY_LEFT);
                    move.walk = !!(held & KEY_UP) - !!(held & KEY_DOWN);
                    move.run = !combat && (!!(held & KEY_B) != controls->reverseRun);
                    if (held & KEY_L) {
                        move.sidestep = lateral;
                        move.quickTurn = (held & KEY_DOWN) && (pressed & (KEY_L | KEY_DOWN));
                        if (lateral || (held & KEY_DOWN)) move.walk = 0;
                        else move.search = !controls->reverseView;
                    } else {
                        move.turn = lateral;
                        move.search = controls->reverseView;
                    }
                }
                if (statueTick(pressed)) {
                    inspectionFadeLength = inspectionFade = StatueRevealVBlanks;
                    roomChanged = true;
                }
                PlayerAction action = statueCamera() ? PlayerPour : pickupAction();
                bool struggling = enemyGrabbed();
                move.struggle = held & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_A | KEY_B);
                if (playerFree || struggling ? playerFreeMove(move) : playerTick(0, 0, action)) {
                    roomTick();
                    roomChanged = true;
                }
                playerSavePose(&point);
                mapDiscover(&point);
                PickupSound pickupSound = pickupTick(pressed);
                if (pickupSound != PickupQuiet) sound = pickupSounds[pickupSound];
                if (phase == MedalDrop && medal.phase == MedalImpact)
                    sound = 9;
                bool canInteract = !wasActive && !combat && !playerCombatLocked() && phase == medal.phase &&
                                   (phase == MedalHanging || phase == MedalFinished);
                unsigned useFade;
                FieldInteraction interaction;
                if (canInteract && (interaction = fieldEventTrigger()).handled) {
                    if (interaction.error) stop(interaction.error);
                    roomChanged |= interaction.changed;
                } else if (canInteract && (pressed & KEY_SELECT) && useFieldItem(ItemNone, &useFade)) {
                    inspectionFadeLength = inspectionFade = useFade;
                    roomChanged = true;
                    previousTime = systemCounterGetTicks();
                    debt = step;
                } else if (canInteract) {
                    RoomExit exit = playerDestination(pressed & KEY_A);
                    TowerPoint tower = pressed & KEY_A ? playerFacingTower() : NoTowerPoint;
                    if ((pressed & KEY_A) && tower == TowerDoor && boilerPowered() && !arenaCleared())
                        exit = (RoomExit){.room = ClockTower, .soundPair = RoomSoundTower};
                    if (tower != NoTowerPoint) gameSetEvent(&point, MarkClockTower, true);
                    if (doorBlocksExit(exit, &point, &sound)) {
                        // The lock or its notice consumes the action.
                    } else if (exit.room != roomCurrent()) {
                        inspectionFade = 0;
                        if (roomEntryScene(roomCurrent(), exit.room) == RoomSceneOtherworldIntro)
                            gameSetEvent(&point, MarkCourtyardQuestion, true);
                        changeRoom(exit, roomCurrent(), false);
                        enteringRoom = !fieldEventOwnsEntry();
                        roomChanged = true;
                        previousTime = systemCounterGetTicks();
                        debt = step;
                    } else if ((pressed & KEY_A) && playerStartAscent()) {
                        inspectionFade = 0;
                        roomChanged = true;
                    } else if ((pressed & KEY_A) && (interaction = fieldEventInspect(assetDir, tower)).handled) {
                        if (interaction.error) stop(interaction.error);
                        schoolDirectoryFlags |= interaction.townFlags;
                        if (interaction.notebook) {
                            radioSilence();
                            gameStateCapture(&point, piano.solved, schoolDirectoryFlags);
                            paperMapClose();
                            inventoryUiHide();
                            if (notebookMenu(assetDir, false, -1, &point) == NotebookMissingArt)
                                stop("Missing notebook.dat");
                        }
                        roomChanged |= interaction.changed;
                        if (interaction.resetClock) {
                            inspectionFadeLength = inspectionFade = interaction.fade;
                            previousTime = systemCounterGetTicks();
                            debt = step;
                        }
                    } else if (pressed & KEY_A) {
                        if (roomCurrent() == MusicRoom && !piano.solved && playerFacingPiano())
                            inRoom = false;
                        else if (playerFacingJammedDoor(&point)) {
                            if (schoolDoorStart(DoorJammedMessage, 0)) sound = DoorJammed;
                        } else if (roomCurrent() != MusicRoom || phase == MedalFinished)
                            pickupStart();
                    }
                }
            } else if (!piano.checking && (pressed & KEY_B) && hasRoom) {
                inRoom = true;
            } else {
                sound = pianoUpdate(&piano, &assets.keys,
                        !!(held & KEY_RIGHT) - !!(held & KEY_LEFT),
                        !!(held & KEY_DOWN) - !!(held & KEY_UP),
                        pressed & KEY_A, pressed & KEY_B, stepUs);
                if (piano.solved && hasRoom) {
                    inRoom = true;
                    playerWarpForMedal();
                    medallionStart(&medal);
                }
            }
            fieldAudioPlay(sound);
            pressed = 0;
            debt -= step;
        }

        if (roomStreaming()) {
            GameState pose;
            playerSavePose(&pose);
            int changed = roomStreamUpdate(pose.x, pose.z);
            if (changed < 0) stop("Invalid sector data.");
            if (changed) {
                previousTime = systemCounterGetTicks();
                roomChanged = true;
            }
        }
        lightingScreen(inRoom && lightingBrightness(), fieldEventBorder());
        int imageIndex = inRoom ? 2 : piano.checking;
        if (inRoom && !churchBellMapActive() && (previousImage != imageIndex || roomChanged)) {
            roomDraw(&medal);
            bgShow(0);
        } else if (!inRoom && previousImage != imageIndex) {
            bgHide(0);
            bgShow(bg);
            const Background *image = &assets.images[piano.checking];
            memcpy(bgGetGfxPtr(bg), image->pixels, sizeof image->pixels);
            memcpy(BG_PALETTE, image->palette, sizeof image->palette);
        }
        if (inRoom) {
            if (!fieldEventDraw(bg)) pickupDrawPrompt(bg);
            updateBoilerHum();
            churchBellUpdateAudio();
            updateValveWater();
        }
        previousImage = imageIndex;
        oamSetXY(&oamMain, 0, ((piano.x >> 12) + 160) * 4 / 5,
                              ((piano.y >> 12) + 120) * 4 / 5);
        oamSetHidden(&oamMain, 0, !piano.checking || piano.waitUs != 0);
        oamUpdate(&oamMain);
    }
}
