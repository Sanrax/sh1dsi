#include <nds.h>
#include <string.h>
#include "field_event.h"
#include "field_audio.h"
#include "field_door.h"
#include "field_message.h"
#include "map_discovery.h"
#include "map_trigger.h"
#include "arena.h"
#include "boiler_gate.h"
#include "boiler_return.h"
#include "church_bell.h"
#include "cinematic.h"
#include "dahlia.h"
#include "cheryl.h"
#include "cafe.h"
#include "cafe_exit.h"
#include "town_note.h"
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
#include "room_contract.h"
#include "overlay_table.h"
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

typedef enum {
    NoFieldEvent, Dialogue, ChurchBell, LockerBody, Locker, RoofDrain, RoofValve,
    BoilerGate, ShotgunStall, ArenaLift, ArenaIntro, ArenaVictory,
    DrawbridgePanel, PhoneCall, CardSlot, Ladder, FieldEventCount
} EventId;

// Event_Update selects one callback. SysState_EventCallback_Update keeps
// that selection until the handler returns control to gameplay. The DS
// still ticks pickups and statue motion alongside the player.
static EventId owner;

static bool begin(EventId id, bool started)
{
    if (!started || owner) return false;
    owner = id;
    return true;
}

typedef struct {
    bool (*active)(void);
    void (*update)(FieldEventUpdate *event);
    void (*draw)(int bg);
    unsigned flags;
    void (*cancel)(void);
} FieldEvent;

static const FieldEvent events[FieldEventCount];

// IDs emitted by map_interactions in tools/room.py.
typedef enum {
    InspectKeyDrain, InspectBallDrain, TurnRoofValve, TurnNorthValve, TurnSouthValve,
    PressBoilerSwitch, InspectTowerInside, InspectLobbyFan,
    InspectHand, InspectSlot, InspectStall, InspectLocker, InspectDirectory, InspectBridge,
    InspectNotebook, AnswerPhone, InspectScore, InspectPiano, InspectCafeExit,
    ReadSchoolNote, InspectSketchbook, ReadDoghouseNote, InspectKennel,
    UnlockLevinHouse, InspectKeyMap, InspectLocks,
    SelectTownEast, SelectTownWest, SelectTownSouth, InteractionCount
} Interaction;
_Static_assert((int)InteractionCount == InteractionKinds, "interaction IDs");

typedef struct {
    int32_t x, z;
    uint8_t room, action, param0, param1; // Facing angle/width or TouchAabb half extents.
} InteractionPoint;

_Static_assert(sizeof(InteractionPoint) == 12, "interaction point layout");
static InteractionPoint interactionPoints[InteractionLimit];
static unsigned interactionCount;

static bool townGroupPoint(const InteractionPoint *point)
{
    return point->action >= SelectTownEast && point->action <= SelectTownSouth;
}

bool fieldEventLoadInteractions(FILE *file, MapOverlay layout, MapOverlay active)
{
    interactionCount = 0;
    OverlayTables blocks;
    if (!overlayTablesRead(file, "SHIE", 6, sizeof *interactionPoints, VisitBytes,
                           layout, active, &blocks)) return false;
    unsigned count = blocks.layout.first;
    if (count > InteractionLimit || fseek(file, blocks.layout.offset, SEEK_SET) ||
        (count && fread(interactionPoints, sizeof *interactionPoints, count, file) != count))
        return false;
    const int limit = 512*4096;
    for (unsigned i = 0; i < count; i++) {
        const InteractionPoint *point = &interactionPoints[i];
        const RoomDescription *info = roomDescription(point->room);
        if (!info || info->overlay != layout || point->action >= InteractionCount ||
            (!point->param1 && point->param0) ||
            (townGroupPoint(point) && (layout != MapOldTown || !point->param0 || !point->param1)) ||
            point->x < -limit || point->x > limit || point->z < -limit || point->z > limit)
            return false;
    }
    if ((active != layout && fseek(file, blocks.active.offset +
                                  blocks.active.first*sizeof *interactionPoints, SEEK_SET)) ||
        !mapLoadVisits(file, blocks.active.second, active)) return false;
    interactionCount = count;
    return true;
}

static bool facingPoint(const InteractionPoint *point)
{
    return point->room == roomCurrent() && !townGroupPoint(point) &&
           (point->param1 ? playerFacingMapEdge(point->x, point->z, point->param0, point->param1)
                          : playerFacingPoint(point->x, point->z));
}

// MAP2_S00 events 196–199 are exclusive, even without a button press.
static bool townGroupTrigger(GameState *state)
{
    for (unsigned i = 0; i < interactionCount; i++) {
        const InteractionPoint *point = &interactionPoints[i];
        if (point->room != state->room || !townGroupPoint(point)) continue;
        if (mapTriggerContains(state, point->x, point->z, MapTriggerBox, point->param0, point->param1) &&
            gameTownSelect(state, point->action - SelectTownEast)) return true;
    }
    return false;
}

static bool facingAction(Interaction action)
{
    for (unsigned i = 0; i < interactionCount; i++)
        if (interactionPoints[i].action == action && facingPoint(&interactionPoints[i])) return true;
    return false;
}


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
            .error = begin(ArenaLift, arenaStartLift()) ? NULL : "Update the boiler room with the asset converter."};
    bool active = ((features & RoomFeaturePhone) && facingAction(AnswerPhone) && begin(PhoneCall, phoneStart())) ||
                  ((features & RoomFeatureLocker) && begin(LockerBody, lockerBodyStart()));
    return (FieldInteraction){.handled = active, .changed = active};
}

static FieldInteraction drain(const char *directory, DrainPoint point, bool plug)
{
    if ((point == HangingKeyDrain && gameEvent(&activeGame, ClassroomKeyTaken)) ||
        (plug && !roofDrainCanPlug(point))) return (FieldInteraction){0};
    bool ok = begin(RoofDrain, roofDrainStart(directory, point, plug));
    if (ok) setBrightness(1, 0);
    return started(ok, "Missing or invalid roofdrain.dat.");
}

static FieldInteraction levinLock(FieldEventAsset open)
{
    return started(begin(Dialogue, fieldDoorLevin(open)), "Missing or invalid house door message.");
}

static FieldInteraction rearLocks(FieldEventAsset open)
{
    return started(begin(Dialogue, townLocksStart(open)), "Missing or invalid lock inspection.");
}

static FieldInteraction inspect(const char *directory, TowerPoint tower, FieldEventAsset open)
{
    FieldInteraction result = {.handled = true, .changed = true};
    for (unsigned i = 0; i < interactionCount; i++) {
        const InteractionPoint *point = &interactionPoints[i];
        if (!facingPoint(point)) continue;
        switch (point->action) {
        case UnlockLevinHouse:
            if (gameEvent(&activeGame, LevinDoorOpen)) continue;
            return levinLock(open);
        case InspectLocks:
            if (gameEvent(&activeGame, EclipseDoorOpen)) continue;
            return rearLocks(open);
        case InspectKeyMap:
            return started(townNoteStart(open, WallKeyMap), "Missing or invalid key map.");
        case ReadSchoolNote:
            if (gameEvent(&activeGame, SchoolNoteTaken)) continue;
            return started(townNoteStart(open, SchoolNote), "Missing or invalid school note.");
        case InspectSketchbook:
            return started(townNoteStart(open, Sketchbook), "Missing or invalid sketchbook.");
        case ReadDoghouseNote:
            if (gameEvent(&activeGame, DoghouseNoteTaken)) continue;
            return started(townNoteStart(open, DoghouseNote), "Missing or invalid doghouse note.");
        case InspectKennel:
            if (!gameEvent(&activeGame, DoghouseNoteTaken) || gameEvent(&activeGame, HouseKeyTaken)) continue;
            return started(townNoteStart(open, Kennel), "Missing or invalid doghouse inspection.");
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
            result.changed = begin(BoilerGate, boilerGateStart(point->action == TurnNorthValve ? 1 : 2));
            return result;
        case TurnRoofValve:
            if (!begin(RoofValve, roofValveStart(directory))) return started(false, "Missing or invalid roofvalve.dat.");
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
            return started(begin(ShotgunStall, shotgunStallStart(directory)), "Missing or invalid shotgunstall.dat.");
        case InspectLocker:
            if (!begin(Locker, lockerStart(directory))) return started(false, "Missing or invalid locker.dat.");
            setBrightness(1, 0);
            return started(true, NULL);
        case InspectDirectory: {
            bool mark = pickupGordonKeyTaken();
            result = inspected(teacherDirectoryInspect(directory, mark), "Missing or invalid teacherdirectory.dat.");
            if (mark) result.townFlags = GordonAddressMarked;
            return result;
        }
        case InspectBridge:
            begin(DrawbridgePanel, drawbridgeStart(false));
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
        [UnlockLevinHouse] = ItemHouseKey,
        [InspectHand] = ItemChemical, [InspectSlot] = ItemPictureCard,
        [InspectBallDrain] = ItemRubberBall, [InspectBridge] = ItemDrawbridgeKey
    };
    FieldInteraction none = {0};
    if (owner || (item && !inventoryAmount(item))) return none;
    // The shortcut historically includes the Gordon key. Other keyed doors
    // accept the explicit inventory choice or the regular door action.
    ItemId key = item ? item : ItemGordonKey;
    if (inventoryAmount(key) && fieldDoorUseKey(open, key, &none)) return started(true, NULL);
    if (none.error) return none;
    for (unsigned i = 0; i < interactionCount; i++) {
        const InteractionPoint *point = &interactionPoints[i];
        // MAP2_S00 entries 74-76 dispatch the same callback for any key.
        if (point->action == InspectLocks && item >= ItemKeyOfLion && item <= ItemKeyOfScarecrow &&
            !gameEvent(&activeGame, EclipseDoorOpen) && facingPoint(point))
            return rearLocks(open);
        ItemId need = required[point->action];
        if (!need || (item && item != need) || !facingPoint(point) || !inventoryAmount(need)) continue;
        switch (point->action) {
        case UnlockLevinHouse:
            if (gameEvent(&activeGame, LevinDoorOpen)) return none;
            return levinLock(open);
        case InspectHand:
            if (!statueStart()) return none;
            setBrightness(1, 0);
            return usePuzzleItem(need, started(true, NULL));
        case InspectSlot:
            if (slotUnlocked()) return none;
            return usePuzzleItem(need, started(begin(CardSlot, slotStart(directory)), "Missing or invalid cardslot.dat."));
        case InspectBallDrain:
            return usePuzzleItem(need, drain(directory, RubberBallDrain, true));
        case InspectBridge:
            return begin(DrawbridgePanel, drawbridgeStart(true)) ? usePuzzleItem(need, started(true, NULL)) : none;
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
static FieldInteraction interact(const char *directory, FieldEventAsset open, GameState *state,
                                 unsigned pressed, bool pianoSolved)
{
    if (roomOverlay(roomCurrent()) == Map0S00 && gameEvent(state, 1)) {
        if (roomCurrent() == AlleyEntrance) openingAlleyTick(state);
        if (!gameEvent(state, 2)) {
            int route = openingFootstepRoute(state, pressed & KEY_A);
            if (route >= 0)
                return started(openingStartFootsteps(open, route), "Missing or invalid footsteps scene.");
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
    if (roomOverlay(roomCurrent()) == MapOldTown && townGroupTrigger(state))
        return (FieldInteraction){.handled=true, .changed=true};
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
    if (begin(Ladder, playerStartAscent())) return (FieldInteraction){.handled = true, .changed = true};
    // A conditional callback can precede a fallback ReadMessage at
    // the same point (MAP2_S00 events 57 and 58).
    result = inspect(directory, tower, open);
    if (result.handled || fieldMessageInspect(open,state,&result)) return result;
    result.handled = true;
    bool piano = roomFeatures(roomCurrent()) & RoomFeaturePiano;
    if (!fieldDoorInspect(open, state, &result) && (!piano || pianoSolved)) {
        pickupStart();
        if (!pickupPreviewMap(open)) result.error = "Missing or invalid map preview.";
    }
    return result;
}

FieldInteraction fieldEventInteract(const char *directory, FieldEventAsset open, GameState *state,
                                    unsigned pressed, bool pianoSolved)
{
    if (owner) return (FieldInteraction){0};
    FieldInteraction result = interact(directory, open, state, pressed, pianoSolved);
    // Includes the closed-gate reminder started by fieldDoorBlocks.
    if (result.handled && !result.error && !owner) begin(Dialogue, cinematicActive());
    return result;
}

unsigned fieldEventChurchFlags(void) { return activeGame.schoolFlags & (ChurchFilmSeen | DahliaSeen); }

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
    if (!gameSetEvent(state,flag,true)) return;
    // MAP2_S00 callbacks 13-15 cross out only marks Harry has copied.
    // The standing callbacks see Event_ItemTake's temporary flag. The
    // Woodman callback waits for InvItemCmd_AddItem before marking.
    if (flag == LionTaken && gameEvent(state,FinneyKeyArrow)) gameSetEvent(state,FinneyKeyFound,true);
    if (flag == WoodmanTaken && gameEvent(state,DogYardKeyLine)) gameSetEvent(state,DogYardKeyFound,true);
    if (flag == ScarecrowTaken && gameEvent(state,EllroyKeyCircle)) gameSetEvent(state,EllroyKeyFound,true);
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

static void releaseRoomData(void)
{
    pickupUnloadField();
    cherylUnload();
    cafeWindowUnload();
    statueUnload();
}

void fieldEventLeaveRoom(RoomId from)
{
    if (events[owner].cancel) events[owner].cancel();
    owner = NoFieldEvent;
    releaseRoomData();
    unsigned features = roomFeatures(from);
    if (features & RoomFeatureDrawbridge) drawbridgeUnload();
    if (features & RoomFeaturePhone) phoneUnload();
    if (features & RoomFeatureLocker) lockerBodyUnload();
    if (features & RoomFeatureBoilerLift) {
        boilerGateUnload();
        arenaUnloadLift();
    }
    if (features & RoomFeatureArena) arenaUnload();
}

const char *fieldEventLoadRoom(FieldArrival entry, GameState *state, const char *directory, FieldEventAsset open)
{
    static bool latchLoaded;
    RoomId room = entry.room;
    const RoomDescription *info = roomDescription(room);
    unsigned features = info->features;
    if (info->overlay == MapOldTown && roomOverlay(entry.from) != MapOldTown) gameTownEnter(state);
    if ((features & RoomFeatureWestLatch) && !latchLoaded) {
        FILE *file = open("westlatch");
        if (!file) return "Missing westlatch.dat.";
        latchLoaded = westLatchLoad(file) && fgetc(file) == EOF && !ferror(file);
        fclose(file);
        if (!latchLoaded) return "Invalid westlatch.dat.";
    }
    if ((features & RoomFeaturePhone) && !phoneComplete() && !phoneLoad(directory))
        return "Missing or invalid phone.dat.\nRun the asset converter.";
    if ((features & RoomFeatureArena) && !splitHeadLoad(directory))
        return "Missing or invalid splithead.dat.\nRun the asset converter.";
    if ((features & RoomFeatureChurch) && !readAsset(open, "churchitems", pickupLoadChurchItems))
        return "Missing or invalid church item data.";
    if ((features & RoomFeatureDrawbridge) && !readAsset(open, "bridgepanel", drawbridgeLoad))
        return "Missing or invalid bridge panel data.";
    // A restored overlay shares geometry but replaces the inspection events.
    const char *messages = roomOverlay(room) == info->overlay ? info->messages : NULL;
    if (!fieldMessageLoad(messages, open)) return "Invalid field messages.";
    if (info->pickups) {
        FILE *file = open(info->pickups);
        bool ok = file && pickupLoadField(file, state);
        if (file) fclose(file);
        if (!ok) return "Missing or invalid pickup data.";
    }
    if (room == Cafe) cafeWindowRestore(state);
    if (!(features & RoomFeatureBell) || !arenaCleared()) churchBellUnloadAudio();
    else if ((entry.scene != RoomSceneChurchBell || churchBellMarked()) && !churchBellHasAudio() &&
             !readAsset(open, "churchbell", churchBellLoadAudio))
        return "Missing or invalid church bell data.";
    return NULL;
}

// These shots take the camera after positioning the player, before the door closes.
const char *fieldEventBeginArrival(FieldArrival entry, FieldEventAsset open)
{
    // MAP2_S00 72 sets 158 on arrival. The automatic event 71 runs
    // once, before normal control, and sets 159 on exit from the scene.
    if (entry.scene == RoomSceneEclipse && !gameEvent(&activeGame, EclipseSeen)) {
        gameSetEvent(&activeGame, EclipseEntered, true);
        if (!begin(Dialogue, townEclipseStart(open))) return "Missing or invalid eclipse scene.";
    }
    if (entry.scene == RoomSceneCafeExit && !gameEvent(&activeGame, CafeExitSeen) &&
        !begin(Dialogue, cafeExitStart(open)))
        return "Missing or invalid Cafe exit scene.";
    if (entry.scene == RoomSceneChurchBell && arenaCleared() && !churchBellMarked() &&
        !begin(ChurchBell, readAsset(open, "churchbell", churchBellStart)))
        return "Missing or invalid church bell data.";
    if (entry.scene == RoomSceneOtherworldIntro && !begin(Dialogue, otherworldStartIntro(open)))
        return "Missing or invalid courtyard dialogue.";
    if (roomFeatures(entry.room) & RoomFeatureArena) {
        arenaEnter(entry.reason == EntryContinue);
        begin(ArenaIntro, arenaIntroActive());
    }
    begin(Ladder, playerLadderActive());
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

const char *fieldEventStartRoom(FieldArrival entry, GameState *state, const char *directory, FieldEventAsset open)
{
    if (entry.reason == EntryContinue) return NULL;
    RoomId room = entry.room;
    if ((room == AlleyEntrance || room == NightmareAlley || room == AlleyDeadEnd || room == AlleyAmbush) &&
        !alleyEnter(room, entry.from, open)) return "Missing or invalid alley data.";
    if (entry.scene == RoomSceneCafeWake) {
        fieldMovie(directory, open, "cafefilm");
        gameSetEvent(state,39,true);
        if (!begin(Dialogue, cafeStart(open))) return "Missing or invalid Cafe scene.";
        gameSetEvent(state,40,true);
    }
    if (entry.scene == RoomSceneBoilerReturn) {
        // MAP1_S06 tick events 1 and 2. SysState_Fmv_Update completes
        // the film on either playback or skip, before the dialogue starts.
        if (!gameEvent(state, AlessaFilmSeen)) {
            fieldMovie(directory, open, "alessa");
            gameSetEvent(state, AlessaFilmSeen, true);
        }
        if (!gameEvent(state, BoilerReturnSeen) && !begin(Dialogue, boilerReturnStart(open)))
            return "Missing or invalid boiler room dialogue data.";
        return NULL;
    }
    if (entry.scene == RoomSceneOpening) {
        fieldMovie(directory, open, "openingfilm");
        if (!cherylLoad(open)) return "Missing or invalid Cheryl data.";
        if (!begin(Dialogue, openingStart(open))) return "Missing or invalid opening scene.";
    }
    unsigned features = roomFeatures(room);
    if (features & RoomFeatureChurch) {
        if (!(state->schoolFlags & ChurchFilmSeen)) {
            fieldMovie(directory, open, "churchfilm");
            gameSetSchoolFlags(state, ChurchFilmSeen);
        }
        if (!(state->schoolFlags & DahliaSeen) && !begin(Dialogue, dahliaStart(open))) return "Missing or invalid church scene data.";
    }
    return NULL;
}

static void updateCinematic(FieldEventUpdate *event)
{
    bool church = dahliaActive(), cafe = cafeActive(), leaving = cafeExitActive();
    bool fadeNote = townNoteFadesOnReturn() || townLocksVisible();
    unsigned opening = cherylSceneFlag(event->state);
    if (!opening) opening = openingSceneFlag();
    if (!opening) opening = alleySceneFlag(event->state);
    SceneStep step = cinematicTick(event->pressed & cinematicButtons());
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
    if (fadeNote) {
        event->result->fade = 25;
        event->result->blackout = true;
    } else if (church || leaving) {
        if (church) gameSetSchoolFlags(event->state, DahliaSeen);
        event->result->fade = church ? DahliaReturnFade : 24;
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

static const FieldEvent events[FieldEventCount] = {
    [Dialogue] = {cinematicActive, updateCinematic, cinematicDraw, LockFlashlight | OwnEntry, cinematicCancel},
    [ChurchBell] = {churchBellActive, updateChurchBell, churchBellDraw, OwnEntry, churchBellCancel},
    [LockerBody] = {lockerBodyActive, updateLockerBody, NULL, LockFlashlight, lockerBodyUnload},
    [Locker] = {lockerActive, updateLocker, NULL, LockFlashlight, lockerCancel},
    [RoofDrain] = {roofDrainActive, updateRoofDrain, NULL, LockFlashlight, roofDrainCancel},
    [RoofValve] = {roofValveActive, updateRoofValve, roofValveDrawPrompt, LockFlashlight, roofValveCancel},
    [BoilerGate] = {boilerGateActive, updateBoilerGate, boilerGateDrawPrompt, LockFlashlight, boilerGateUnload},
    [ShotgunStall] = {shotgunStallActive, updateShotgunStall, NULL, LockFlashlight, shotgunStallCancel},
    [ArenaLift] = {arenaLiftActive, updateArenaLift, NULL, LockFlashlight, arenaUnloadLift},
    [ArenaIntro] = {inArenaIntro, updateArenaIntro, NULL, LockFlashlight, arenaUnload},
    [ArenaVictory] = {inArenaVictory, updateArenaVictory, NULL, LockFlashlight, NULL},
    [DrawbridgePanel] = {drawbridgeActive, updateDrawbridge, drawbridgeDrawPrompt, 0, drawbridgeUnload},
    [PhoneCall] = {phoneActive, updatePhone, phoneDrawText, LockFlashlight, phoneUnload},
    [CardSlot] = {slotActive, updateCardSlot, slotDrawPrompt, LockFlashlight, slotCancel},
    [Ladder] = {playerLadderActive, updateLadder, NULL, OwnEntry, playerLadderCancel},
};

void fieldEventAbandon(int bg)
{
    owner = NoFieldEvent;
    cinematicBorderReset();
    // Room resources can remain loaded after their event becomes inactive.
    for (unsigned i = 1; i < FieldEventCount; i++)
        if (events[i].cancel) events[i].cancel();
    pickupCancel();
    releaseRoomData();
    weaponInterrupt();
    bgHide(bg);
}

bool fieldEventCamera(CameraPose *view, int *projection)
{
    switch (owner) {
    case Dialogue:
        if (!cinematicOwnsCamera()) return false;
        *projection = cinematicProjection();
        *view = cinematicView();
        return true;
    case ChurchBell:
        *projection = 376;
        return churchBellView(view);
    case CardSlot:
        *projection = 376;
        *view = slotView;
        return true;
    case PhoneCall:
        *projection = phoneProjection();
        return phoneView(view);
    case RoofValve:
        if (roofValveCloseCamera()) *projection = 376;
        return roofValveView(view);
    case ShotgunStall:
        *projection = 376;
        return shotgunStallView(view);
    case ArenaLift:
        *projection = arenaLiftProjection();
        return false;
    case ArenaIntro:
        *projection = 376;
        *view = arenaIntroView;
        return true;
    case Locker: return lockerView(view);
    case LockerBody: return lockerBodyView(view);
    default: return false;
    }
}

bool fieldEventModal(void)
{
    return owner || pickupActive() || statueActive() || inArenaVictory();
}

bool fieldEventLocksFlashlight(void)
{
    return pickupActive() || (roomFeatures(roomCurrent()) & RoomFeatureArena) ||
           (events[owner].flags & LockFlashlight);
}

bool fieldEventCoversRoom(void)
{
    return cafeExitMapActive() || churchBellMapActive() || townNoteScreen() || townLocksVisible();
}

bool fieldEventOwnsEntry(void)
{
    return (events[owner].flags & OwnEntry) != 0;
}

bool fieldEventTick(unsigned pressed, GameState *state, const FieldEventSounds *sounds, FieldEventResult *result)
{
    // Combat can start the victory sequence without an interaction.
    if (!owner && inArenaVictory()) owner = ArenaVictory;
    if (!owner) {
        if (roomFeatures(roomCurrent()) & RoomFeatureArena) arenaTick(false);
        return false;
    }
    *result = (FieldEventResult){.destination = roomCurrent()};
    FieldEventUpdate update = {pressed, state, sounds, result};
    const FieldEvent *event = &events[owner];
    event->update(&update);
    if (result->destination != roomCurrent() || !event->active()) owner = NoFieldEvent;
    return true;
}

void fieldEventDraw(int bg)
{
    const FieldEvent *event = &events[owner];
    if (event->draw) event->draw(bg);
    // The held phone shot can outlast its modal update.
    else if (roomFeatures(roomCurrent()) & RoomFeaturePhone) phoneDrawText(bg);
    else pickupDrawPrompt(bg);
}
