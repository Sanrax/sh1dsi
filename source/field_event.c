#include <nds.h>
#include <string.h>
#include "field_event.h"
#include "field_audio.h"
#include "field_door.h"
#include "field_message.h"
#include "map_discovery.h"
#include "arena.h"
#include "boiler_gate.h"
#include "boiler_return.h"
#include "church_bell.h"
#include "cinematic.h"
#include "dahlia.h"
#include "cheryl.h"
#include "cafe.h"
#include "drawbridge.h"
#include "game_state.h"
#include "inspection.h"
#include "inventory_ui.h"
#include "locker_body.h"
#include "movie.h"
#include "music.h"
#include "menu_screen.h"
#include "otherworld.h"
#include "opening.h"
#include "alley.h"
#include "phone.h"
#include "pickup.h"
#include "room_catalog.h"
#include "weapon.h"
#include "shotgun_stall.h"
#include "split_head.h"
#include "statue.h"

typedef struct {
    unsigned pressed;
    GameState *state;
    const FieldEventSounds *sounds;
    FieldEventResult *result;
} FieldEventUpdate;

enum { LockFlashlight = 1, OwnEntry = 2 };

typedef struct {
    bool (*active)(void);
    void (*update)(FieldEventUpdate *event);
    void (*draw)(int bg);
    unsigned flags;
    bool (*overlayVisible)(void);
    void (*cancel)(void);
} FieldEvent;

static unsigned churchFlags;

// IDs emitted by map_interactions in tools/room.py.
typedef enum {
    InspectKeyDrain, InspectBallDrain, TurnRoofValve, TurnNorthValve, TurnSouthValve,
    PressBoilerSwitch, InspectTowerInside, InspectLobbyFan,
    InspectHand, InspectSlot, InspectStall, InspectLocker, InspectDirectory, InspectBridge,
    InspectNotebook, AnswerPhone, InspectScore, InspectPiano, InspectCafeExit, InteractionCount
} Interaction;

typedef struct {
    int32_t x, z;
    uint8_t room, action, axis, width;
} InteractionPoint;

_Static_assert(sizeof(InteractionPoint) == 12, "interaction point layout");
enum { MaxInteractionPoints = 32 };
static InteractionPoint interactionPoints[MaxInteractionPoints];
static unsigned interactionCount;

bool fieldEventLoadInteractions(FILE *file)
{
    struct { char magic[4]; uint16_t version, count; uint32_t visits; } header;
    InteractionPoint points[MaxInteractionPoints];
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHIE", 4) ||
        header.version != 2 || !header.count || header.count > MaxInteractionPoints ||
        fread(points, sizeof points[0], header.count, file) != header.count ||
        !mapLoadVisits(file, header.visits) ||
        fgetc(file) != EOF || ferror(file))
        return false;

    unsigned actions = 0;
    const int limit = 512*4096;
    for (unsigned i = 0; i < header.count; i++) {
        const InteractionPoint *point = &points[i];
        if (!roomAssetName(point->room) || point->action >= InteractionCount ||
            point->axis >= 4 || !point->width ||
            point->x < -limit || point->x > limit || point->z < -limit || point->z > limit)
            return false;
        actions |= 1u << point->action;
    }
    if (actions != (1u << InteractionCount)-1) return false;
    memcpy(interactionPoints, points, header.count*sizeof points[0]);
    interactionCount = header.count;
    return true;
}

static bool facingPoint(const InteractionPoint *point)
{
    return point->room == roomCurrent() &&
           playerFacingMapEdge(point->x, point->z, point->axis, point->width);
}

static bool facingAction(Interaction action)
{
    for (unsigned i = 0; i < interactionCount; i++)
        if (interactionPoints[i].action == action && facingPoint(&interactionPoints[i])) return true;
    return false;
}

bool fieldEventFacingHand(void) { return facingAction(InspectHand); }

static FieldInteraction started(bool ok, const char *error)
{
    return (FieldInteraction){.handled = true, .changed = ok, .resetClock = true,
                              .error = ok ? NULL : error};
}

static FieldInteraction inspected(unsigned fade, const char *error)
{
    FieldInteraction result = started(fade != 0, error);
    result.fade = fade;
    return result;
}

static FieldInteraction trigger(void)
{
    unsigned features = roomFeatures(roomCurrent());
    if ((features & RoomFeatureBoilerLift) && playerOnBoilerLift())
        return (FieldInteraction){.handled = true, .changed = true,
            .error = arenaStartLift() ? NULL : "Update the boiler room with the asset converter."};
    bool active = ((features & RoomFeaturePhone) && facingAction(AnswerPhone) && phoneStart()) ||
                  ((features & RoomFeatureLocker) && lockerBodyStart());
    return (FieldInteraction){.handled = active, .changed = active};
}

static FieldInteraction drain(const char *directory, DrainPoint point, bool plug)
{
    if ((point == HangingKeyDrain && (roofDrainFlags() & ClassroomKeyTaken)) ||
        (plug && !roofDrainCanPlug(point))) return (FieldInteraction){0};
    bool ok = roofDrainStart(directory, point, plug);
    if (ok) setBrightness(1, 0);
    return started(ok, "Missing or invalid roofdrain.dat.");
}

static FieldInteraction inspect(const char *directory, TowerPoint tower)
{
    FieldInteraction result = {.handled = true, .changed = true};
    for (unsigned i = 0; i < interactionCount; i++) {
        const InteractionPoint *point = &interactionPoints[i];
        if (!facingPoint(point)) continue;
        switch (point->action) {
        case PressBoilerSwitch:
            if (arenaCleared()) continue;
            boilerStart();
            return result;
        case InspectTowerInside:
            towerDoorStart();
            return result;
        case InspectLobbyFan:
            lobbyFanStart();
            return result;
        case TurnNorthValve:
        case TurnSouthValve:
            result.changed = boilerGateStart(point->action == TurnNorthValve ? 1 : 2);
            return result;
        case TurnRoofValve:
            if (!roofValveStart(directory)) return started(false, "Missing or invalid roofvalve.dat.");
            setBrightness(1, 0);
            return started(true, NULL);
        case InspectKeyDrain: return drain(directory, HangingKeyDrain, false);
        case InspectBallDrain: return drain(directory, RubberBallDrain, false);
        case InspectHand:
            if (statueOpened()) continue;
            return inspected(handInspect(directory), "Missing or invalid hand.dat.");
        case InspectSlot:
            if (slotUnlocked()) continue;
            lightingScreen(false);
            return inspected(slotInspect(directory), "Missing or invalid cardslot.dat.");
        case InspectStall:
            if (shotgunStallOpened()) continue;
            return started(shotgunStallStart(directory), "Missing or invalid shotgunstall.dat.");
        case InspectLocker:
            if (!lockerStart(directory)) return started(false, "Missing or invalid locker.dat.");
            setBrightness(1, 0);
            return started(true, NULL);
        case InspectDirectory: {
            bool mark = pickupGordonKeyTaken();
            result = inspected(teacherDirectoryInspect(directory, mark), "Missing or invalid teacherdirectory.dat.");
            if (mark) result.townFlags = GordonAddressMarked;
            return result;
        }
        case InspectBridge:
            drawbridgeStart(false);
            return result;
        case InspectScore:
            return inspected(scoreInspect(directory), "Missing or invalid score.dat.");
        case InspectPiano:
            result.piano = result.resetClock = true;
            return result;
        case InspectCafeExit: continue; // Handled before overlapping notices.
        case InspectNotebook:
            result.notebook = result.resetClock = true;
            return result;
        }
    }
    if (tower != NoTowerPoint) return inspected(towerInspect(directory, tower), "Missing or invalid tower.dat.");
    return (FieldInteraction){0};
}

static void towerSound(bool chime)
{
    fieldAudioPlay(chime ? TowerChime : InsertMedallion);
}

// Inventory step 11 spends an item only after the matching event accepts
// it. Door keys are committed separately when their notice is acknowledged.
static FieldInteraction usePuzzleItem(ItemId item, FieldInteraction result)
{
    if (result.handled && !result.error) inventoryRemove(item, 1);
    return result;
}

FieldInteraction fieldEventUse(const char *directory, FieldEventAsset open, ItemId item)
{
    static const ItemId required[InteractionCount] = {
        [InspectHand] = ItemChemical, [InspectSlot] = ItemPictureCard,
        [InspectBallDrain] = ItemRubberBall, [InspectBridge] = ItemDrawbridgeKey
    };
    FieldInteraction none = {0};
    if (item && !inventoryAmount(item)) return none;
    // The shortcut historically includes the Gordon key. Other keyed doors
    // accept the explicit inventory choice or the regular door action.
    ItemId key = item ? item : ItemGordonKey;
    if (inventoryAmount(key) && fieldDoorUseKey(open, key, &none)) return started(true, NULL);
    if (none.error) return none;
    for (unsigned i = 0; i < interactionCount; i++) {
        const InteractionPoint *point = &interactionPoints[i];
        ItemId need = required[point->action];
        if (!need || (item && item != need) || !facingPoint(point) || !inventoryAmount(need)) continue;
        switch (point->action) {
        case InspectHand:
            if (!statueStart()) return none;
            setBrightness(1, 0);
            return usePuzzleItem(need, started(true, NULL));
        case InspectSlot:
            if (slotUnlocked()) return none;
            return usePuzzleItem(need, started(slotStart(directory), "Missing or invalid cardslot.dat."));
        case InspectBallDrain:
            return usePuzzleItem(need, drain(directory, RubberBallDrain, true));
        case InspectBridge:
            return drawbridgeStart(true) ? usePuzzleItem(need, started(true, NULL)) : none;
        }
    }
    TowerPoint tower = playerFacingTower();
    ItemId medal = tower == GoldenSun ? ItemGoldMedallion : ItemSilverMedallion;
    if ((item && item != medal) || !towerCanPlace(tower)) return none;
    unsigned fade = towerPlace(directory, tower, towerSound);
    return usePuzzleItem(medal, inspected(fade, "Missing or invalid tower.dat."));
}

static void fieldMovie(const char *directory, FieldEventAsset open, const char *name);

// A trigger owns its input tick. Stairs may fire without A, but a blocked
// door must never fall through to a pickup or another facing interaction.
FieldInteraction fieldEventInteract(const char *directory, FieldEventAsset open, GameState *state,
                                    unsigned pressed, bool pianoSolved)
{
    if (roomOverlay(roomCurrent()) == Map0S00 && gameEvent(state, 1)) {
        if (roomCurrent() == AlleyEntrance) openingAlleyTick(state);
        if (!gameEvent(state, 2)) {
            int route = openingFootstepRoute(state, pressed & KEY_A);
            if (route >= 0)
                return started(openingStartFootsteps(open, route, state), "Missing or invalid footsteps scene.");
        } else if (!gameEvent(state, 3)) {
            fieldMovie(directory, open, "sighting");
            gameSetEvent(state, 3, true);
        }
        if (gameEvent(state, 3) && !gameEvent(state, 4)) {
            return started(cherylStart(open), "Missing or invalid sighting dialogue.");
        }
        if (gameEvent(state, 4) && !gameEvent(state, 13)) {
            cherylChaseTick(state);
            unsigned point = openingChasePoint(state);
            if (point >= 15 && point <= 17)
                return started(cherylEnterAlley(state, point == 17), "Cannot start alley scene.");
            if (point >= 11 && point <= 14)
                return started(openingRedirect(open, state, point), "Missing or invalid chase dialogue.");
        }
        const Cinematic *scene = gameEvent(state, 14) ? alleyTrigger(state) : NULL;
        if (!scene && (pressed & KEY_A)) scene = openingInspect(state);
        if (scene) {
            if (!scene->prepare) playerStopMovement();
            return started(cinematicStart(scene, open), "Missing or invalid street dialogue.");
        }
    }
    if (roomCurrent() == Cafe) {
        if (gameEvent(state,38) && !gameEvent(state,42)) {
            if (!cafeWindowLoad(open)) return started(false,"Missing or invalid window scene.");
            cafeWindowTick(state);
        }
        if (gameEvent(state,47) && !gameEvent(state,48) && !gameEnemyAlive(Map0S01,0))
            return started(cafeStartDeath(open),"Missing or invalid Cafe dialogue.");
        if ((pressed & KEY_A) && gameEvent(state,43) && !gameEvent(state,45) && facingAction(InspectCafeExit))
            return started(fieldMusicSelect(Map0S01,state,open) && cafeStartAttack(open),
                           "Missing or invalid radio scene.");
    }
    FieldInteraction result = trigger();
    if (result.handled) return result;
    if (pressed & KEY_SELECT) {
        result = fieldEventUse(directory, open, ItemNone);
        if (result.handled || result.error) return result;
    }

    bool action = pressed & KEY_A;
    RoomExit exit = playerDestination(action);
    TowerPoint tower = action ? playerFacingTower() : NoTowerPoint;
    if (tower == TowerDoor && boilerPowered() && !arenaCleared())
        exit = (RoomExit){.room = ClockTower, .soundPair = RoomSoundTower};
    if (tower != NoTowerPoint) gameSetEvent(state, MarkClockTower, true);
    if (fieldDoorBlocks(open, exit, state, &result)) {
        result.handled = true;
        return result;
    }
    if (exit.room != roomCurrent()) {
        if (exit.room == AlleyEntrance) gameSetEvent(state, 13, true);
        if (roomCurrent() == AlleyEntrance && exit.room == NightmareAlley) {
            gameSetEvent(state, 14, true);
            gameSetEvent(state, 18, true);
        }
        if (roomEntryScene(roomCurrent(), exit.room) == RoomSceneOtherworldIntro)
            gameSetEvent(state, MarkCourtyardQuestion, true);
        return (FieldInteraction){.exit = exit, .handled = true, .changed = true, .resetClock = true};
    }
    if (!action) return result;
    if (playerStartAscent()) return (FieldInteraction){.handled = true, .changed = true};
    if (fieldMessageInspect(open,state,&result)) return result;
    result = inspect(directory, tower);
    if (result.handled) return result;
    result.handled = true;
    bool piano = roomFeatures(roomCurrent()) & RoomFeaturePiano;
    if (!fieldDoorInspect(open, state, &result) && (!piano || pianoSolved)) {
        pickupStart();
        if (!pickupPreviewMap(open)) result.error = "Missing or invalid map preview.";
    }
    return result;
}

unsigned fieldEventChurchFlags(void) { return churchFlags; }

void fieldEventRestoreChurch(unsigned flags)
{
    churchFlags = flags & (ChurchFilmSeen | DahliaSeen);
}

static bool readAsset(FieldEventAsset open, const char *name, bool (*read)(FILE *))
{
    FILE *file = open(name);
    if (!file) return false;
    bool valid = read(file);
    fclose(file);
    return valid;
}

bool fieldEventDefeat(GameState *state)
{
    if (roomOverlay(roomCurrent()) != Map0S00 || !gameEvent(state,24)) return false;
    openingWake(state);
    return true;
}

void fieldEventCollect(GameState *state, unsigned flag)
{
    gameSetEvent(state,flag,true);
    if (roomCurrent() == Cafe) {
        // MAP0_S01 MapEvent_MapItemTake and Map_WorldObjectsUpdate.
        if (flag == 38) {
            state->x = 18784;
            state->z = 1094800;
            state->yaw = 1024;
            playerRestorePose(state);
        }
        if (gameEvent(state,35) && gameEvent(state,38)) gameSetEvent(state,43,true);
    }
}

void fieldEventLeaveRoom(RoomId from)
{
    pickupUnloadField();
    cherylUnload();
    cafeWindowUnload();
    statueUnload();
    if (roomFeatures(from) & RoomFeatureDrawbridge) drawbridgeUnload();
}

const char *fieldEventPrepareArrival(RoomId from, RoomId next, const char *directory, FieldEventAsset open)
{
    static bool latchLoaded;
    if (roomOverlay(from) != roomOverlay(next)) playerHoldMatch(false);
    unsigned entering = roomFeatures(next);
    if ((entering & RoomFeatureWestLatch) && !latchLoaded) {
        FILE *file = open("westlatch");
        if (!file) return "Missing westlatch.dat.";
        latchLoaded = westLatchLoad(file) && fgetc(file) == EOF && !ferror(file);
        fclose(file);
        if (!latchLoaded) return "Invalid westlatch.dat.";
    }
    if ((entering & RoomFeatureFlashlightOff) && arenaCleared()) lightingExtinguishFlashlight();
    unsigned features = roomFeatures(from);
    if (features & RoomFeaturePhone) phoneUnload();
    if (next != from) {
        if (features & RoomFeatureLocker) lockerBodyUnload();
        if (features & RoomFeatureBoilerLift) {
            boilerGateUnload();
            arenaUnloadLift();
        }
        if (features & RoomFeatureArena) arenaUnload();
    }
    if ((entering & RoomFeaturePhone) && !phoneComplete() && !phoneLoad(directory))
        return "Missing or invalid phone.dat.\nRun the asset converter.";
    return NULL;
}

const char *fieldEventBeginArrival(RoomId from, RoomId next, const char *directory, FieldEventAsset open)
{
    unsigned features = roomFeatures(next);
    RoomEntryScene scene = roomEntryScene(from, next);
    if ((features & RoomFeatureBell) && arenaCleared()) {
        bool playScene = scene == RoomSceneChurchBell && !churchBellMarked();
        if ((playScene || !churchBellHasAudio()) &&
            !readAsset(open, "churchbell", playScene ? churchBellStart : churchBellLoadAudio))
            return "Missing or invalid church bell data.";
    } else {
        churchBellUnloadAudio();
    }
    if (scene == RoomSceneOtherworldIntro && !otherworldStartIntro(open))
        return "Missing or invalid courtyard dialogue.";
    if (features & RoomFeatureArena) {
        if (!splitHeadLoad(directory)) return "Missing or invalid splithead.dat.\nRun the asset converter.";
        arenaEnter(false);
    }
    return NULL;
}

static void fieldMovie(const char *directory, FieldEventAsset open, const char *name)
{
    inventoryUiHide();
    FILE *file = open(name);
    bool ok = file && moviePlay(file);
    const char *message = file ? movieError() : "Cannot open movie file";
    if (file) fclose(file);
    if (ok) return;
    MenuScreen *screen = menuOpen(directory, 3);
    if (screen) {
        menuMovieNotice(screen, message);
        menuClose(screen);
    }
}

const char *fieldEventStartRoom(RoomId room, RoomId from, GameState *state,
                                const char *directory, FieldEventAsset open)
{
    RoomEntryScene entry = roomEntryScene(from, room);
    if ((room == AlleyEntrance || room == NightmareAlley || room == AlleyDeadEnd || room == AlleyAmbush) &&
        !alleyEnter(room, from, open)) return "Missing or invalid alley data.";
    if (!fieldMessageLoad(roomDescription(room)->messages,open)) return "Invalid field messages.";
    const char *pickups = roomDescription(room)->pickups;
    if (pickups) {
        FILE *file = open(pickups);
        bool ok = file && pickupLoadField(file,state);
        if (file) fclose(file);
        if (!ok) return "Missing or invalid pickup data.";
    }
    if (room == Cafe) cafeWindowRestore(state);
    if (entry == RoomSceneCafeWake) {
        playerStart(state);
        fieldMovie(directory, open, "cafefilm");
        gameSetEvent(state,39,true);
        if (!cafeStart(open)) return "Missing or invalid Cafe scene.";
        gameSetEvent(state,40,true);
    }
    if (entry == RoomSceneBoilerReturn) {
        fieldMovie(directory, open, "alessa");
        return boilerReturnStart(open) ? NULL : "Missing or invalid boiler room dialogue data.";
    }
    if (entry == RoomSceneOpening) {
        fieldMovie(directory, open, "openingfilm");
        if (!cherylLoad(open)) return "Missing or invalid Cheryl data.";
        if (!openingStart(open)) return "Missing or invalid opening scene.";
    }
    unsigned features = roomFeatures(room);
    if (features & RoomFeatureChurch) {
        if (!readAsset(open, "churchitems", pickupLoadChurchItems)) return "Missing or invalid church item data.";
        if (from && !(churchFlags & ChurchFilmSeen)) {
            fieldMovie(directory, open, "churchfilm");
            churchFlags |= ChurchFilmSeen;
        }
        if (!(churchFlags & DahliaSeen) && !dahliaStart(open)) return "Missing or invalid church scene data.";
    }
    if ((features & RoomFeatureDrawbridge) && !readAsset(open, "bridgepanel", drawbridgeLoad))
        return "Missing or invalid bridge panel data.";
    return NULL;
}

static void updateCinematic(FieldEventUpdate *event)
{
    bool church = dahliaActive(), cafe = cafeActive();
    unsigned opening = cherylSceneFlag(event->state);
    if (!opening) opening = openingSceneFlag();
    if (!opening) opening = alleySceneFlag(event->state);
    SceneStep step = cinematicTick(event->pressed & (cinematicReading() ? KEY_A | KEY_B | KEY_START : KEY_START));
    event->result->audioError = step == SceneError;
    event->result->changed = step != SceneHeld;
    if (step != SceneFinished) return;
    if (cafe) {
        // The skip branch rejoins step 48 before the handgun is given.
        if (inventoryAdd(ItemHandgun,1)) weaponCollect(ItemHandgun);
        gameSetEvent(event->state,49,true);
    }
    if (opening) gameSetEvent(event->state, opening, true);
    if (opening == 24) {
        event->result->destination = AlleyAmbush;
        event->result->revealRoom = true;
        event->result->resetClock = true;
    }
    if (opening == 7) {
        gameSetEvent(event->state, 6, true);
        gameSetEvent(event->state, 8, true);
    }
    event->result->clearOverlay = true;
    if (church) {
        churchFlags |= DahliaSeen;
        event->result->fade = DahliaReturnFade;
        event->result->blackout = true;
    } else setBrightness(1, 0);
}

static void updateChurchBell(FieldEventUpdate *event)
{
    churchBellTick(event->pressed);
    if (!churchBellMapActive()) event->result->changed = playerTick(0, 0, PlayerMove);
    if (!churchBellActive()) {
        event->result->fade = ChurchBellReturnFade;
        event->result->changed = true;
    }
}

static void updateLockerBody(FieldEventUpdate *event)
{
    event->result->changed = lockerBodyTick();
}

static void updateLocker(FieldEventUpdate *event)
{
    event->result->changed = lockerTick(event->pressed);
    if (!lockerActive()) {
        event->result->fade = LockerRevealVBlanks;
        event->result->resetClock = true;
    }
}

static void updateRoofDrain(FieldEventUpdate *event)
{
    bool reveal;
    event->result->changed = roofDrainTick(&reveal, event->sounds->drainBall);
    if (reveal) {
        event->result->fade = RoofDrainRevealVBlanks;
        event->result->resetClock = true;
    }
}

static void updateRoofValve(FieldEventUpdate *event)
{
    event->result->changed = roofValveTick(event->pressed, event->sounds->valve);
}

static void updateBoilerGate(FieldEventUpdate *event)
{
    event->result->changed = boilerGateTick(event->pressed);
}

static void updateShotgunStall(FieldEventUpdate *event)
{
    event->result->changed = shotgunStallTick();
}

static void updateArenaLift(FieldEventUpdate *event)
{
    if (arenaTickLift()) {
        event->result->destination = SplitHeadArena;
        event->result->revealRoom = true;
        event->result->resetClock = true;
        event->result->changed = true;
    } else {
        setBrightness(1, arenaLiftBrightness());
        event->result->changed = !(event->state->ticks & 1);
    }
}

static bool inArenaIntro(void)
{
    return (roomFeatures(roomCurrent()) & RoomFeatureArena) && arenaIntroActive();
}

static void updateArenaIntro(FieldEventUpdate *event)
{
    arenaTick(event->pressed & KEY_START);
    event->result->changed = !arenaIntroActive() || playerTick(0, 0, PlayerMove);
}

static bool inArenaVictory(void)
{
    return (roomFeatures(roomCurrent()) & RoomFeatureArena) && splitHeadKilled();
}

static void updateArenaVictory(FieldEventUpdate *event)
{
    weaponInterrupt();
    event->result->changed = playerTick(0, 0, PlayerMove);
    if (arenaTickVictory()) {
        event->result->destination = BoilerRoom;
        event->result->changed = event->result->resetClock = true;
    }
}

static void updateDrawbridge(FieldEventUpdate *event)
{
    drawbridgeTick(event->pressed);
    playerTick(0, 0, PlayerMove);
    event->result->changed = true;
}

static bool phoneOverlayVisible(void)
{
    return roomFeatures(roomCurrent()) & RoomFeaturePhone;
}

static void updatePhone(FieldEventUpdate *event)
{
    event->result->changed = phoneTick(event->pressed);
    if (!phoneActive()) {
        event->result->fade = PhoneReveal;
        event->result->blackout = true;
    }
}

static void updateCardSlot(FieldEventUpdate *event)
{
    event->result->changed = slotTick(event->pressed, event->sounds->slot);
    if (!slotActive()) event->result->fade = SlotRevealVBlanks;
}

static void updateLadder(FieldEventUpdate *event)
{
    RoomId arrival = roomCurrent();
    event->result->changed = playerLadderTick(event->pressed & KEY_START, &arrival);
    if (arrival != roomCurrent()) {
        event->result->destination = arrival;
        event->result->resetClock = true;
    }
    if (!playerLadderActive()) event->result->fade = LadderRevealVBlanks;
}

enum {
    Dialogue, ChurchBell, LockerBody, Locker, RoofDrain, RoofValve,
    BoilerGate, ShotgunStall, ArenaLift, ArenaIntro, ArenaVictory,
    DrawbridgePanel, PhoneCall, CardSlot, Ladder
};

// An overlay can outlast its update, as in the held phone shot.
static const FieldEvent events[] = {
    [Dialogue] = {cinematicActive, updateCinematic, cinematicDraw, LockFlashlight | OwnEntry, NULL, cinematicCancel},
    [ChurchBell] = {churchBellActive, updateChurchBell, churchBellDraw, OwnEntry, NULL, churchBellCancel},
    [LockerBody] = {lockerBodyActive, updateLockerBody, NULL, LockFlashlight, NULL, lockerBodyUnload},
    [Locker] = {lockerActive, updateLocker, NULL, LockFlashlight, NULL, lockerCancel},
    [RoofDrain] = {roofDrainActive, updateRoofDrain, NULL, LockFlashlight, NULL, roofDrainCancel},
    [RoofValve] = {roofValveActive, updateRoofValve, roofValveDrawPrompt, LockFlashlight, NULL, roofValveCancel},
    [BoilerGate] = {boilerGateActive, updateBoilerGate, boilerGateDrawPrompt, LockFlashlight, NULL, boilerGateUnload},
    [ShotgunStall] = {shotgunStallActive, updateShotgunStall, NULL, LockFlashlight, NULL, shotgunStallCancel},
    [ArenaLift] = {arenaLiftActive, updateArenaLift, NULL, LockFlashlight, NULL, arenaUnloadLift},
    [ArenaIntro] = {inArenaIntro, updateArenaIntro, NULL, LockFlashlight, NULL, arenaUnload},
    [ArenaVictory] = {inArenaVictory, updateArenaVictory, NULL, LockFlashlight, NULL, NULL},
    [DrawbridgePanel] = {drawbridgeActive, updateDrawbridge, drawbridgeDrawPrompt, 0, NULL, drawbridgeUnload},
    [PhoneCall] = {phoneActive, updatePhone, phoneDrawText, LockFlashlight, phoneOverlayVisible, phoneUnload},
    [CardSlot] = {slotActive, updateCardSlot, slotDrawPrompt, LockFlashlight, NULL, slotCancel},
    [Ladder] = {playerLadderActive, updateLadder, NULL, OwnEntry, NULL, playerLadderCancel},
};

void fieldEventAbandon(int bg)
{
    cinematicBorderReset();
    // Room resources can remain loaded after their event becomes inactive.
    for (unsigned i = 0; i < sizeof events/sizeof events[0]; i++)
        if (events[i].cancel) events[i].cancel();
    pickupCancel();
    pickupUnloadField();
    cherylUnload();
    cafeWindowUnload();
    statueUnload();
    weaponInterrupt();
    bgHide(bg);
}

static const FieldEvent *activeEvent(void)
{
    for (unsigned i = 0; i < sizeof events/sizeof events[0]; i++)
        if (events[i].active()) return &events[i];
    return NULL;
}

bool fieldEventActive(void)
{
    return activeEvent() != NULL;
}

static bool hasFlag(unsigned flag)
{
    for (unsigned i = 0; i < sizeof events/sizeof events[0]; i++)
        if ((events[i].flags & flag) && events[i].active()) return true;
    return false;
}

bool fieldEventLocksFlashlight(void)
{
    return (roomFeatures(roomCurrent()) & RoomFeatureArena) || hasFlag(LockFlashlight);
}

bool fieldEventOwnsEntry(void)
{
    return hasFlag(OwnEntry);
}

bool fieldEventTick(unsigned pressed, GameState *state, const FieldEventSounds *sounds, FieldEventResult *result)
{
    const FieldEvent *event = activeEvent();
    if (!event) {
        if (roomFeatures(roomCurrent()) & RoomFeatureArena) arenaTick(false);
        return false;
    }
    *result = (FieldEventResult){.destination = roomCurrent()};
    FieldEventUpdate update = {pressed, state, sounds, result};
    event->update(&update);
    return true;
}

bool fieldEventDraw(int bg)
{
    static const unsigned overlayOrder[] = {
        Dialogue, DrawbridgePanel, ChurchBell,
        PhoneCall, CardSlot, RoofValve, BoilerGate
    };
    for (unsigned i = 0; i < sizeof overlayOrder/sizeof overlayOrder[0]; i++) {
        const FieldEvent *event = &events[overlayOrder[i]];
        if (event->overlayVisible ? event->overlayVisible() : event->active()) {
            event->draw(bg);
            return true;
        }
    }
    return false;
}
