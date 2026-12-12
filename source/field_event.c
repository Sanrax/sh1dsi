#include <nds.h>
#include <string.h>
#include "field_event.h"
#include "arena.h"
#include "boiler_gate.h"
#include "boiler_return.h"
#include "church_bell.h"
#include "dahlia.h"
#include "drawbridge.h"
#include "game_state.h"
#include "inspection.h"
#include "locker_body.h"
#include "movie.h"
#include "otherworld.h"
#include "phone.h"
#include "pickup.h"
#include "firearm.h"
#include "shotgun_stall.h"
#include "split_head.h"
#include "statue.h"

typedef struct {
    unsigned pressed;
    uint32_t ticks;
    const FieldEventSounds *sounds;
    FieldEventResult *result;
} FieldEventUpdate;

enum { LockFlashlight = 1, OwnEntry = 2 };

typedef struct {
    bool (*active)(void);
    void (*update)(FieldEventUpdate *event);
    void (*draw)(int bg);
    unsigned flags;
    int (*border)(void);
    bool (*overlayVisible)(void);
    void (*cancel)(void);
} FieldEvent;

static unsigned churchFlags;

// IDs emitted by map_interactions in tools/room.py.
typedef enum {
    InspectKeyDrain, InspectBallDrain, TurnRoofValve, TurnNorthValve, TurnSouthValve,
    PressBoilerSwitch, InspectTowerInside, InspectLobbyFan,
    InteractionCount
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
    struct { char magic[4]; uint16_t version, count; } header;
    InteractionPoint points[MaxInteractionPoints];
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHIE", 4) ||
        header.version != 1 || !header.count || header.count > MaxInteractionPoints ||
        fread(points, sizeof points[0], header.count, file) != header.count ||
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

FieldInteraction fieldEventInteract(const char *directory, ItemId item)
{
    SchoolRoom room = roomCurrent();
    for (unsigned i = 0; i < interactionCount; i++) {
        const InteractionPoint *point = &interactionPoints[i];
        if (point->room != room ||
            (item != ItemNone && (item != ItemRubberBall || point->action != InspectBallDrain)) ||
            !playerFacingMapEdge(point->x, point->z, point->axis, point->width))
            continue;

        switch (point->action) {
        case PressBoilerSwitch:
            if (arenaCleared()) continue;
            boilerStart();
            return (FieldInteraction){.handled = true, .changed = true};
        case InspectTowerInside:
            towerDoorStart();
            return (FieldInteraction){.handled = true, .changed = true};
        case InspectLobbyFan:
            lobbyFanStart();
            return (FieldInteraction){.handled = true, .changed = true};
        case TurnNorthValve:
        case TurnSouthValve: {
            unsigned valve = point->action == TurnNorthValve ? 1 : 2;
            return (FieldInteraction){.handled = true, .changed = boilerGateStart(valve)};
        }
        default:
            break;
        }
        const char *error;
        if (point->action == TurnRoofValve) {
            error = roofValveStart(directory) ? NULL : "Missing or invalid roofvalve.dat.";
        } else {
            bool plug = item == ItemRubberBall;
            DrainPoint drain = point->action == InspectKeyDrain ? HangingKeyDrain : RubberBallDrain;
            if ((drain == HangingKeyDrain && (roofDrainFlags() & ClassroomKeyTaken)) ||
                (plug && !roofDrainCanPlug(drain))) continue;
            error = roofDrainStart(directory, drain, plug) ? NULL : "Missing or invalid roofdrain.dat.";
        }
        if (error) return (FieldInteraction){.error = error, .handled = true};
        setBrightness(1, 0);
        return (FieldInteraction){.handled = true, .changed = true, .resetClock = true};
    }
    return (FieldInteraction){0};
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

static bool startDahlia(FieldEventAsset open)
{
    FILE *scene = open("dahlia");
    FILE *voices = open("dahliavoices");
    bool valid = scene && voices && dahliaStart(scene, voices);
    if (scene) fclose(scene);
    if (!valid && voices) fclose(voices);
    return valid;
}

const char *fieldEventPrepareArrival(SchoolRoom from, SchoolRoom next, const char *directory)
{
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
    if ((roomFeatures(next) & RoomFeaturePhone) && !phoneComplete() && !phoneLoad(directory))
        return "Missing or invalid phone.dat.\nRun the asset converter.";
    return NULL;
}

const char *fieldEventBeginArrival(SchoolRoom from, SchoolRoom next, const char *directory, FieldEventAsset open, bool inspector)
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
    if (!inspector && scene == RoomSceneOtherworldIntro) otherworldStartIntro();
    if (features & RoomFeatureArena) {
        if (!splitHeadLoad(directory)) return "Missing or invalid splithead.dat.\nRun the asset converter.";
        arenaEnter(inspector);
    }
    return NULL;
}

const char *fieldEventStartBoilerReturn(FieldEventAsset open)
{
    if (!readAsset(open, "alessa", moviePlay)) return "Missing or invalid Alessa movie data.";
    if (!readAsset(open, "boilerreturn", boilerReturnStart)) return "Missing or invalid boiler room dialogue data.";
    return NULL;
}

const char *fieldEventStartRoom(SchoolRoom room, bool arrival, FieldEventAsset open)
{
    unsigned features = roomFeatures(room);
    if (features & RoomFeatureChurch) {
        if (!readAsset(open, "churchitems", pickupLoadChurchItems)) return "Missing or invalid church item data.";
        if (arrival && !(churchFlags & ChurchFilmSeen)) {
            if (!readAsset(open, "churchfilm", moviePlay)) return "Missing or invalid Balkan Church movie data.";
            churchFlags |= ChurchFilmSeen;
        }
        if (!(churchFlags & DahliaSeen) && !startDahlia(open)) return "Missing or invalid church scene data.";
    }
    if ((features & RoomFeatureDrawbridge) && !readAsset(open, "bridgepanel", drawbridgeLoad))
        return "Missing or invalid bridge panel data.";
    return NULL;
}

static void updateOtherworld(FieldEventUpdate *event)
{
    event->result->changed = otherworldTickIntro(event->pressed & KEY_START);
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
        event->result->changed = !(event->ticks & 1);
    }
}

static bool inArenaIntro(void)
{
    return roomCurrent() == SplitHeadArena && arenaIntroActive();
}

static void updateArenaIntro(FieldEventUpdate *event)
{
    arenaTick(event->pressed & KEY_START);
    event->result->changed = !arenaIntroActive() || playerTick(0, 0, PlayerMove);
}

static bool inArenaVictory(void)
{
    return roomCurrent() == SplitHeadArena && splitHeadKilled();
}

static void updateArenaVictory(FieldEventUpdate *event)
{
    firearmInterrupt();
    event->result->changed = playerTick(0, 0, PlayerMove);
    event->result->arenaVictory = arenaTickVictory();
}

static void updateBoilerReturn(FieldEventUpdate *event)
{
    event->result->changed = boilerReturnTick(event->pressed & KEY_START);
}

static void updateDahlia(FieldEventUpdate *event)
{
    event->result->audioError = !dahliaTick(event->pressed & KEY_START, event->sounds->churchDoor);
    event->result->changed = true;
    if (!dahliaActive()) {
        churchFlags |= DahliaSeen;
        event->result->clearOverlay = true;
        event->result->fade = DahliaReturnFade;
        event->result->blackout = true;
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
    return roomCurrent() == TeachersNorth;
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
    SchoolRoom arrival = roomCurrent();
    event->result->changed = playerLadderTick(event->pressed & KEY_START, &arrival);
    if (arrival != roomCurrent()) {
        event->result->destination = arrival;
        event->result->resetClock = true;
    }
    if (!playerLadderActive()) event->result->fade = LadderRevealVBlanks;
}

static int letterbox(void)
{
    return 19;
}

enum {
    OtherworldIntro, ChurchBell, LockerBody, Locker, RoofDrain, RoofValve,
    BoilerGate, ShotgunStall, ArenaLift, ArenaIntro, ArenaVictory, BoilerReturn,
    DahliaDialogue, DrawbridgePanel, PhoneCall, CardSlot, Ladder
};

// Update order follows the existing route. Overlay and border can belong to
// a different event, such as the held phone shot after its update completes.
static const FieldEvent events[] = {
    [OtherworldIntro] = {otherworldIntroActive, updateOtherworld, otherworldDrawSubtitle, LockFlashlight | OwnEntry, letterbox, NULL, otherworldCancelIntro},
    [ChurchBell] = {churchBellActive, updateChurchBell, churchBellDraw, OwnEntry, letterbox, NULL, churchBellCancel},
    [LockerBody] = {lockerBodyActive, updateLockerBody, NULL, LockFlashlight, NULL, NULL, lockerBodyUnload},
    [Locker] = {lockerActive, updateLocker, NULL, LockFlashlight, NULL, NULL, lockerCancel},
    [RoofDrain] = {roofDrainActive, updateRoofDrain, NULL, LockFlashlight, NULL, NULL, roofDrainCancel},
    [RoofValve] = {roofValveActive, updateRoofValve, roofValveDrawPrompt, LockFlashlight, roofValveBorder, NULL, roofValveCancel},
    [BoilerGate] = {boilerGateActive, updateBoilerGate, boilerGateDrawPrompt, LockFlashlight, NULL, NULL, boilerGateUnload},
    [ShotgunStall] = {shotgunStallActive, updateShotgunStall, NULL, LockFlashlight, letterbox, NULL, shotgunStallCancel},
    [ArenaLift] = {arenaLiftActive, updateArenaLift, NULL, LockFlashlight, arenaLiftBorder, NULL, arenaUnloadLift},
    [ArenaIntro] = {inArenaIntro, updateArenaIntro, NULL, LockFlashlight, letterbox, NULL, arenaUnload},
    [ArenaVictory] = {inArenaVictory, updateArenaVictory, NULL, LockFlashlight, NULL, NULL, NULL},
    [BoilerReturn] = {boilerReturnActive, updateBoilerReturn, boilerReturnDrawSubtitle, LockFlashlight, letterbox, NULL, boilerReturnCancel},
    [DahliaDialogue] = {dahliaActive, updateDahlia, dahliaDrawSubtitle, OwnEntry, NULL, NULL, dahliaCancel},
    [DrawbridgePanel] = {drawbridgeActive, updateDrawbridge, drawbridgeDrawPrompt, 0, NULL, NULL, drawbridgeUnload},
    [PhoneCall] = {phoneActive, updatePhone, phoneDrawText, LockFlashlight, phoneBorder, phoneOverlayVisible, phoneUnload},
    [CardSlot] = {slotActive, updateCardSlot, slotDrawPrompt, LockFlashlight, letterbox, NULL, slotCancel},
    [Ladder] = {playerLadderActive, updateLadder, NULL, OwnEntry, NULL, NULL, playerLadderCancel},
};

void fieldEventAbandon(int bg)
{
    // Room resources can remain loaded after their event becomes inactive.
    for (unsigned i = 0; i < sizeof events/sizeof events[0]; i++)
        if (events[i].cancel) events[i].cancel();
    pickupCancel();
    statueCancel();
    firearmInterrupt();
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
    return roomCurrent() == SplitHeadArena || hasFlag(LockFlashlight);
}

bool fieldEventOwnsEntry(void)
{
    return hasFlag(OwnEntry);
}

bool fieldEventTick(unsigned pressed, uint32_t ticks, const FieldEventSounds *sounds, FieldEventResult *result)
{
    const FieldEvent *event = activeEvent();
    if (!event) return false;
    *result = (FieldEventResult){.destination = roomCurrent()};
    FieldEventUpdate update = {pressed, ticks, sounds, result};
    event->update(&update);
    return true;
}

bool fieldEventDraw(int bg)
{
    static const unsigned overlayOrder[] = {
        OtherworldIntro, BoilerReturn, DahliaDialogue, DrawbridgePanel, ChurchBell,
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

int fieldEventBorder(void)
{
    static const unsigned borderOrder[] = {
        ArenaLift, OtherworldIntro, BoilerReturn, ChurchBell, CardSlot, ShotgunStall,
        ArenaIntro, RoofValve, PhoneCall
    };
    for (unsigned i = 0; i < sizeof borderOrder/sizeof borderOrder[0]; i++) {
        const FieldEvent *event = &events[borderOrder[i]];
        if (event->active()) return event->border();
    }
    return 6;
}
