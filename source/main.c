#include <fat.h>
#include <nds.h>
#include "audio.h"
#include "music.h"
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
#include "weapon.h"
#include "arena.h"
#include "enemy.h"
#include "vram_layout.h"
#include "game_over.h"
#include "game_menu.h"
#include "church_bell.h"
#include "field_event.h"
#include "cinematic.h"
#include "field_door.h"
#include "inventory_ui.h"
#include "paper_map.h"
#include "map_layout.h"
#include "map_discovery.h"
#include "valve.h"
#include "inspection.h"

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
    setBrightness(1, 0);
    puts(message);
    for (;;) swiWaitForVBlank();
}

static void prepareWeapon(void)
{
    if (!weaponPrepare(assetDir)) stop("Missing or invalid equipment data.\nRun the asset converter.");
}

static const char *loadRoomEnemies(RoomId room)
{
    FILE *files[EnemyTextureSlots];
    unsigned count = 0;
    for (unsigned i = 0; i < EnemyTextureSlots; i++) {
        const char *name = roomEnemyAsset(room, i);
        if (!name) continue;
        FILE *file = openAsset(name);
        if (!file) {
            while (count) fclose(files[--count]);
            return "Missing enemy encounter data.\nRun the asset converter.";
        }
        files[count++] = file;
    }
    if (!count) return NULL;
    bool valid = enemyLoad(files, count, roomOverlay(room));
    while (count) fclose(files[--count]);
    return valid ? NULL : "Invalid enemy encounter data.\nRun the asset converter.";
}

static void playDrainSound(void)
{
    fieldAudioPlay(DrainBallSound);
}

static int waterChannel = -1, boilerChannel = -1;
// The valve cue survives starvation and preemption, even at zero gain.
static bool waterRunning;

static const char *selectRoomAudio(RoomId room, const GameState *state)
{
    FieldBank bank = roomAudioBank(room);
    if (!fieldAudioSelect(bank, openAsset)) return "Missing or invalid field sound bank.";
    if (!fieldMusicSelect(roomOverlay(room), state, openAsset)) return "Missing or invalid music bank.";
    if (bank != FxRoof) {
        waterRunning = false;
        waterChannel = -1;
    }
    if (bank != FxBoiler) boilerChannel = -1;
    return NULL;
}

static void playValveSound(ValveSound sound)
{
    if (sound == ValveCreak || sound == ValveClick) {
        fieldAudioPlay(sound == ValveCreak ? ValveCreakSound : ValveClickSound);
        return;
    }
    audioStop(waterChannel);
    waterRunning = sound == ValveStartWater;
    waterChannel = waterRunning ? fieldAudioLoop(ValveWaterSound, 0) : -1;
}

static void updateValveWater(void)
{
    if (!waterRunning) return;
    unsigned volume = roofValveVolume()*fieldAudioVolume(ValveWaterSound)/4096;
    waterChannel = fieldAudioMaintain(waterChannel, ValveWaterSound, volume);
}

static void playSlotSound(bool unlocked)
{
    fieldAudioPlay(unlocked ? CardUnlock : CardSlide);
}

static void updateBoilerHum(void)
{
    unsigned volume = boilerVolume()*fieldAudioVolume(BoilerHum)/127;
    if (volume) boilerChannel = fieldAudioMaintain(boilerChannel, BoilerHum, volume);
    else {
        audioStop(boilerChannel);
        boilerChannel = -1;
    }
}

static const struct { uint8_t open, close; } doorTones[RoomSoundCount] = {
    [RoomSoundDoor] = {DoorOpen, DoorClose},
    [RoomSoundHall] = {HallOpen, HallClose},
    [RoomSoundTower] = {TowerOpening},
    [RoomSoundGate] = {CherylGate},
    [RoomSoundLanding] = {LandingDoorOpen, LandingDoorClose},
    [RoomSoundAlley] = {AlleyGateOpen, AlleyGateClose},
    [RoomSoundSideHall] = {SideHallOpen, SideHallClose},
    [RoomSoundOtherworld] = {OtherworldDoorOpen, OtherworldDoorClose},
    [RoomSoundRoof] = {RoofDoorOpen, RoofDoorClose},
    [RoomSoundBoiler] = {BoilerDoorOpen, BoilerDoorClose},
};

static void endSession(int bg)
{
    paperMapClose();
    inventoryUiHide();
    fieldEventAbandon(bg);
    enemyUnload();
    radioSilence();
    fieldAudioReset();
    musicStop();
    churchBellUnloadAudio();
    roomRelease();
    waterRunning = false;
    waterChannel = boilerChannel = -1;
}

static const char *loadOverlayTables(RoomId from, RoomId next)
{
    MapOverlay layout = roomDescription(next)->overlay, active = roomOverlay(next);
    if (from && layout == roomDescription(from)->overlay && active == roomOverlay(from)) return NULL;
    FILE *file = openAsset("transitions");
    bool ok = file && roomLoadTransitions(file, layout, active);
    if (file) fclose(file);
    if (!ok) return "Missing or invalid transitions.dat.";
    file = openAsset("interactions");
    ok = file && fieldEventLoadInteractions(file, layout, active);
    if (file) fclose(file);
    return ok ? NULL : "Missing or invalid interactions.dat.";
}

// GameBoot_InGameStartup distinguishes LoadSave from RoomTransition.
// Both use the same map resources. Only transitions play door sounds and
// wait for the loading screen. Scripted swaps may keep the current sector.
static const char *enterRoom(EntryReason reason, RoomExit exit)
{
    bool transition = reason == EntryDoor || reason == EntryScript;
    RoomId from = transition ? roomCurrent() : 0, next = exit.room;
    if (!roomDescription(next) || (unsigned)exit.soundPair >= RoomSoundCount)
        return "Invalid room transition.";
    FieldArrival entry = {reason, from, next, reason == EntryContinue ? RoomSceneNone : roomEntryScene(from, next)};
    if (transition) {
        paperMapClose();
        radioSilence();
        weaponSilence();
        fieldEventLeaveRoom(from);
        enemyUnload();
        if (doorTones[exit.soundPair].open) fieldAudioPlay(doorTones[exit.soundPair].open);
    }
    uint32_t start = systemCounterGetTicks();
    if (transition) {
        // Retire the last geometry submission before remapping texture VRAM.
        setBrightness(1, -16);
        bgHide(0);
        swiWaitForVBlank();
    } else {
        gameStateRestore();
        if (!weaponPrepare(assetDir)) return "Missing or invalid equipment data.";
        FILE *player = openAsset("player");
        bool loaded = player && roomLoadPlayer(player);
        if (player) fclose(player);
        if (!loaded) return "Missing or invalid player.dat.";
    }
    // The paired door pointers belong to the departing overlay. Resolve
    // relative placement before replacing them for destination collision.
    RoomArrival pose;
    int x = activeGame.x, z = activeGame.z;
    bool door = exit.arrival != NULL;
    if (door) {
        pose = roomDoorSpawn(from, exit.arrival, x, z);
        x = exit.arrival->x;
        z = exit.arrival->z;
    }
    const char *error = loadOverlayTables(from, next);
    if (error) return error;
    error = selectRoomAudio(next, &activeGame);
    if (error) return error;
    FILE *file = openRoom(next);
    if (!file) return "Missing room data.\nRun the asset converter.";
    if (!roomLoad(file, next, x, z)) return "Invalid room data.";
    if (!transition) lightingReset(inventoryAmount(ItemFlashlight) && lightingEnabled());
    if (entry.scene == RoomSceneOtherworldIntro) lightingReset(true);
    if (roomOverlay(from) != roomOverlay(next)) playerHoldMatch(false);
    if ((roomFeatures(next) & RoomFeatureFlashlightOff) && arenaCleared()) lightingExtinguishFlashlight();
    error = fieldEventLoadRoom(entry, &activeGame, assetDir, openAsset);
    if (error) return error;
    if (!transition || entry.scene == RoomSceneCafeWake) playerStart(&activeGame);
    else playerEnterRoom(from, exit.stairs, door ? &pose : NULL);
    error = loadRoomEnemies(next);
    if (error) return error;
    error = fieldEventBeginArrival(entry, openAsset);
    if (error) return error;
    updateBoilerHum();
    if (transition) {
        // GameBoot_InGameStartup step 11 includes time spent reading data.
        if (!roomKeepsOverlay(from, next))
            while ((uint32_t)(systemCounterGetTicks()-start) < systemCounterUsecsToTicks(1000000))
                swiWaitForVBlank();
        if (doorTones[exit.soundPair].close) fieldAudioPlay(doorTones[exit.soundPair].close);
    }
    return fieldEventStartRoom(entry, &activeGame, assetDir, openAsset);
}

static void changeRoom(int bg, EntryReason reason, RoomExit exit)
{
    const char *error = enterRoom(reason, exit);
    if (error) {
        endSession(bg);
        stop(error);
    }
}

static void startGame(int bg, Piano *piano, Medallion *medal, LaunchAction launch)
{
    GameState *point = &activeGame;
    if (launch == LaunchFailed) stop("Missing or invalid menu data.");
    *piano = (Piano){0};
    *medal = (Medallion){0};
    bool saved = launch == LaunchSaved && !gameIsClearSave(point);
    if (point->completion.clears) optionsUnlockEndings(assetDir, point->completion.endings);
    if (launch == LaunchQuick) {
        point->room = MusicRoom;
        point->x = -409605;
        point->z = 81765;
        point->yaw = 1024;
        point->inventory.slots[0] = (ItemStack){ItemPocketRadio, 1};
        point->inventory.slots[1] = (ItemStack){ItemFlashlight, 1};
        point->itemToggles = RadioOn;
        // Assume the Old Town and school map pickups before this entry point.
        mapCollect(point, PaperTown);
        mapCollect(point, PaperGround);
        gameSetEvent(point, MarkSchoolCircle, true);
        gameSetEvent(point, MarkSchoolCheck, true);
    } else if (!saved) {
        // MAP0_S00 map point zero, before the opening DMS takes control.
        point->room = OpeningStreet;
        point->x = -25395;
        point->z = 657408;
        point->yaw = 2048;
        point->itemToggles = FlashlightOff;
    }
    piano->solved = (point->flags & PianoSolved) != 0;
    medal->phase = piano->solved ? MedalFinished : MedalHanging;
    EntryReason reason = saved ? EntryContinue : launch == LaunchQuick ? EntryShortcut : EntryNew;
    changeRoom(bg, reason, (RoomExit){.room = point->room});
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
    if (!musicInit(openAsset)) stop("Missing or invalid music routes.");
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
    FILE *notices = openAsset("jammeddoors");
    if (!notices) stop("Missing door notices.");
    bool validNotices = fieldDoorLoadNotices(notices);
    fclose(notices);
    if (!validNotices) stop("Invalid door notices.");
    FILE *movement = openAsset("movement");
    if (!movement) stop("Missing movement data.\nRun the asset converter.");
    bool validMovement = playerLoadMovement(movement);
    fclose(movement);
    if (!validMovement) stop("Invalid movement data.\nRun the asset converter.");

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

    if (!lightingInitBorders()) stop("Border allocation failed");
    systemCounterSetup();
    soundEnable();
    optionsLoad(assetDir);
    Piano piano = {0};
    Medallion medal = {0};
    LaunchAction launch = titleMenu(assetDir, bg, openAsset, &activeGame);
    startGame(bg, &piano, &medal, launch);
    bool inRoom = true;
    int previousImage = -1;
    bool enteringRoom = false;
    bool followMap = false;
    unsigned inspectionFade = 0, inspectionFadeLength = 0;
    uint32_t previousTime = systemCounterGetTicks(), debt = 0, pressed = 0;
    unsigned suppress = keysHeld();
    bool returnToTitle = false;
    // MAP1_S01 keyboard updates once per NTSC-U VBlank in the PS1 reference.
    const unsigned stepUs = 16683;
    const uint32_t step = systemCounterUsecsToTicks(stepUs);
    for (;;) {
        swiWaitForVBlank();
        fieldMusicUpdate(&activeGame, !inRoom, inventoryUiActive());
        bool defeated = playerGameOverReady();
        if (!returnToTitle && defeated && fieldEventDefeat(&activeGame)) {
            changeRoom(bg, EntryScript, (RoomExit){.room = activeGame.room});
            enteringRoom = !fieldEventOwnsEntry();
            previousImage = -1;
            suppress = keysHeld();
            previousTime = systemCounterGetTicks();
            debt = pressed = 0;
            continue;
        }
        if (returnToTitle || defeated) {
            followMap = false;
            endSession(bg);
            if (!returnToTitle && !gameOver(assetDir)) stop("Missing or invalid gameover.dat.\nRun the asset converter.");
            returnToTitle = false;
            launch = titleMenu(assetDir, bg, NULL, &activeGame);
            startGame(bg, &piano, &medal, launch);
            inRoom = true;
            suppress = keysHeld();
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
                if (action == MapLive) paperMapTrack(&activeGame);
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
            .items = inventoryCurrent(), .condition = playerCondition(),
            .equippedWeapon = weaponEquipped(), .radioOn = radioEnabled(),
        };
        bool resumeMap = followMap && !paperMapActive() && inventoryAvailable;
        InventoryIntent intent = {0};
        // Short inspections own input but leave the two buttons in sub VRAM.
        if (!followMap && !cinematicInspecting())
            intent = inventoryUiUpdate(&inventoryView, down, inventoryAvailable);
        if (intent.action == InventoryFailed) stop("Invalid inventory data.");
        if (intent.action == InventoryMap || resumeMap) {
            inventoryUiHide();
            radioSilence();
            weaponSilence();
            gameStateCapture();
            FILE *map = openAsset("papermap");
            MapResult result = paperMapShow(map, assetDir, &activeGame, resumeMap);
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
            weaponSilence();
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
                inventoryUiHide();
                FieldInteraction use = {0};
                if (!playerCombatLocked() && !weaponActive())
                    use = fieldEventUse(assetDir, openAsset, intent.item);
                if (use.error) stop(use.error);
                if (use.handled) {
                    inspectionFadeLength = inspectionFade = use.fade;
                    previousImage = -1;
                } else inventoryUiResult("Can't use it here.", true);
            } else if (intent.action == InventoryUse && playerUseMedicine(intent.item)) {
                inventoryUiResult("Used.", false);
            } else if (intent.action == InventoryEquip && weaponToggleEquip(intent.item)) {
                prepareWeapon();
                inventoryUiResult(weaponEquipped() ? "Equipped." : "Unequipped.", false);
            } else if (intent.action == InventoryReload && weaponReload(intent.item)) {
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
            if (activeGame.ticks != UINT32_MAX) activeGame.ticks++;
            if (inRoom) roomChanged |= particlesTick(activeGame.x, activeGame.z);
            if (inRoom && lightingAllowsFlashlight())
                roomChanged |= lightingTick((pressed & KEY_Y) && inventoryAmount(ItemFlashlight) &&
                                            !pickupActive() && !fieldEventLocksFlashlight());
            static const FieldEventSounds sounds = {playDrainSound, playValveSound, playSlotSound};
            FieldEventResult event;
            if (inRoom && fieldEventTick(pressed, &activeGame, &sounds, &event)) {
                radioSceneTick(activeGame.x, activeGame.z, playerView());
                weaponSilence();
                if (event.audioError) stop("Could not read scene dialogue audio.");
                if (event.destination != roomCurrent()) {
                    playerSavePose(&activeGame);
                    changeRoom(bg, EntryScript, (RoomExit){.room = event.destination});
                    enteringRoom = event.revealRoom;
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
                MedalPhase phase = medal.phase;
                roomChanged |= medallionTick(&medal, pressed & KEY_START);
                if (phase != MedalFinished && medal.phase == MedalFinished) cinematicBorderEnd();
                PlayerMoveInput move = {0};
                bool wasActive = pickupActive() || statueActive();
                bool fieldControl = !wasActive && (medal.phase == MedalHanging || medal.phase == MedalFinished);
                bool playerFree = fieldControl && !playerCombatLocked();
                bool aim = weaponReadyInput(playerFree && weaponEquipped(), controls->weaponSwitch,
                                            held & KEY_R, pressed & KEY_R);
                bool trigger = (pressed | held) & KEY_A;
                bool finishing = playerFinishInput(playerFree && weaponCanFinish(aim), trigger);
                bool combat = finishing || aim || weaponActive();
                int walk = !!(held & KEY_UP) - !!(held & KEY_DOWN);
                if (!finishing) {
                    WeaponAttack attack = weaponTick(aim, trigger, combat && !playerStopped(), walk);
                    if (attack.shot) playerFireWeapon(attack.shot);
                    if (attack.strike) playerMelee(attack.strike);
                }
                if (playerFree) {
                    int lateral = !!(held & KEY_RIGHT) - !!(held & KEY_LEFT);
                    move.walk = walk;
                    // The original jump checks the physical run button even in reversed mode.
                    move.jump = !combat && move.walk < 0 && (held & KEY_B) && !(held & KEY_L);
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
                move.struggle = held & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_A | KEY_B);
                if (fieldControl ? playerFreeMove(move) : playerTick(0, 0, action)) {
                    roomTick();
                    roomChanged = true;
                }
                playerSavePose(&activeGame);
                mapDiscover(&activeGame);
                PickupSound pickupSound = pickupTick(pressed);
                if (pickupSound != PickupQuiet) sound = pickupSounds[pickupSound];
                if (phase == MedalDrop && medal.phase == MedalImpact)
                    sound = 9;
                bool canInteract = !wasActive && !combat && !playerCombatLocked() && phase == medal.phase &&
                                   (phase == MedalHanging || phase == MedalFinished);
                if (canInteract) {
                    FieldInteraction interaction = fieldEventInteract(assetDir, openAsset, &activeGame, pressed, piano.solved);
                    if (interaction.error) stop(interaction.error);
                    activeGame.schoolFlags |= interaction.townFlags;
                    if (interaction.exit.room) {
                        changeRoom(bg, EntryDoor, interaction.exit);
                        enteringRoom = !fieldEventOwnsEntry();
                    } else if (interaction.notebook) {
                        radioSilence();
                        weaponSilence();
                        gameStateCapture();
                        paperMapClose();
                        inventoryUiHide();
                        if (notebookMenu(assetDir, false, -1, &activeGame) == NotebookMissingArt)
                            stop("Missing notebook.dat");
                    } else if (interaction.piano) {
                        weaponSilence();
                        bool check;
                        interaction.fade = pianoInspect(assetDir, &assets.images[0], piano.solved, &check);
                        if (!interaction.fade) stop("Missing or invalid pianotext.dat.");
                        if (check) {
                            piano = (Piano){.checking = true};
                            inRoom = false;
                        }
                    }
                    roomChanged |= interaction.changed;
                    if (interaction.resetClock) {
                        inspectionFadeLength = inspectionFade = interaction.fade;
                        previousTime = systemCounterGetTicks();
                        debt = step;
                    }
                }
            } else if (!piano.checking && (pressed & KEY_B)) {
                inRoom = true;
            } else {
                sound = pianoUpdate(&piano, &assets.keys,
                        !!(held & KEY_RIGHT) - !!(held & KEY_LEFT),
                        !!(held & KEY_DOWN) - !!(held & KEY_UP),
                        pressed & KEY_A, pressed & KEY_B, stepUs);
                if (!piano.checking) {
                    inRoom = true;
                    if (piano.solved) {
                        activeGame.flags |= PianoSolved;
                        playerWarpForMedal();
                        cinematicBorderStart(BorderFade);
                        medallionStart(&medal);
                    }
                }
            }
            if (inRoom) roomChanged |= cinematicBorderTick();
            fieldAudioPlay(sound);
            pressed = 0;
            debt -= step;
        }

        if (roomStreaming()) {
            GameState pose;
            playerSavePose(&pose);
            int changed = roomStreamUpdate(pose.x, pose.z);
            if (changed < 0) {
                endSession(bg);
                stop("Invalid sector data.");
            }
            if (changed) {
                previousTime = systemCounterGetTicks();
                roomChanged = true;
            }
        }
        bool showRoom = inRoom && !churchBellMapActive();
        lightingFieldScreen(showRoom && lightingBrightness(), showRoom ? cinematicBorderShade() : 0);
        int imageIndex = inRoom ? 2 : piano.checking;
        if (showRoom && (previousImage != imageIndex || roomChanged)) {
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
