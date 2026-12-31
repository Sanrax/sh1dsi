#include <nds.h>
#include "field_session.h"
#include "arena.h"
#include "audio.h"
#include "church_bell.h"
#include "enemy.h"
#include "inventory_ui.h"
#include "music.h"
#include "paper_map.h"
#include "pickup.h"
#include "radio.h"
#include "room_catalog.h"
#include "weapon.h"

static FILE *openRoom(RoomId room, FieldEventAsset openAsset)
{
    const char *name = roomAssetName(room);
    if (!name) return NULL;
    FILE *file = openAsset(name);
    if (file) setvbuf(file, NULL, _IOFBF, 16*1024);
    return file;
}

static const char *loadRoomEnemies(RoomId room, FieldEventAsset openAsset)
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
    MapOverlay map = roomOverlay(room);
    unsigned group = map == MapOldTown ? gameTownGroup(&activeGame) : 0;
    bool valid = enemyLoad(files, count, map, group);
    while (count) fclose(files[--count]);
    if (!valid) return "Invalid enemy encounter data.\nRun the asset converter.";
    playerSavePose(&activeGame);
    enemySpawnOnEntry(activeGame.x, activeGame.z);
    return NULL;
}

static void playDrainSound(void)
{
    fieldAudioPlay(DrainBallSound);
}

static int waterChannel = -1, boilerChannel = -1;
// The valve cue survives starvation and preemption, even at zero gain.
static bool waterRunning;

static const char *selectRoomAudio(RoomId room, const GameState *state, FieldEventAsset openAsset)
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

const FieldEventSounds fieldSessionSounds = {playDrainSound, playValveSound, playSlotSound};

void fieldSessionUpdateAudio(void)
{
    updateBoilerHum();
    churchBellUpdateAudio();
    updateValveWater();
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

void fieldSessionEnd(int bg)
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

static const char *loadOverlayTables(RoomId from, RoomId next, FieldEventAsset openAsset)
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
const char *fieldSessionEnter(EntryReason reason, RoomExit exit, const char *assetDir, FieldEventAsset openAsset)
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
    const char *error = loadOverlayTables(from, next, openAsset);
    if (error) return error;
    error = selectRoomAudio(next, &activeGame, openAsset);
    if (error) return error;
    FILE *file = openRoom(next, openAsset);
    if (!file) return "Missing room data.\nRun the asset converter.";
    if (!roomLoad(file, next, x, z)) return "Invalid room data.";
    if (!transition) lightingReset(inventoryAmount(ItemFlashlight) && lightingEnabled());
    if (entry.scene == RoomSceneOtherworldIntro) lightingReset(true);
    if (roomOverlay(from) != roomOverlay(next)) playerHoldMatch(false);
    if ((roomFeatures(next) & RoomFeatureFlashlightOff) && arenaCleared()) lightingExtinguishFlashlight();
    error = fieldEventLoadRoom(entry, &activeGame, assetDir, openAsset);
    if (error) return error;
    if (!transition || entry.scene == RoomSceneCafeWake) playerStart(&activeGame, !transition);
    else playerEnterRoom(from, exit.stairs, door ? &pose : NULL);
    error = loadRoomEnemies(next, openAsset);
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
