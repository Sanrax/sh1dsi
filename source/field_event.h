#ifndef SH1_FIELD_EVENT_H
#define SH1_FIELD_EVENT_H

#include "inventory.h"
#include "player.h"
#include "room.h"
#include "valve.h"

typedef struct {
    void (*drainBall)(void);
    void (*valve)(ValveSound sound);
    void (*slot)(bool unlocked);
} FieldEventSounds;

typedef struct {
    RoomId destination;
    unsigned fade;
    bool changed, resetClock, revealRoom, blackout;
    bool clearOverlay, audioError;
} FieldEventResult;

typedef struct {
    const char *error;
    RoomExit exit;
    unsigned fade, townFlags;
    bool handled, changed, resetClock, notebook, piano;
} FieldInteraction;

typedef FILE *(*FieldEventAsset)(const char *name);

bool fieldEventLoadInteractions(FILE *file, MapOverlay layout, MapOverlay active);
FieldInteraction fieldEventInteract(const char *directory, FieldEventAsset open, GameState *state,
                                    unsigned pressed, bool pianoSolved);
// ItemNone selects the contextual shortcut, never an arbitrary inventory slot.
FieldInteraction fieldEventUse(const char *directory, FieldEventAsset open, ItemId item);

typedef enum { EntryNew, EntryShortcut, EntryContinue, EntryDoor, EntryScript } EntryReason;
typedef struct {
    EntryReason reason;
    RoomId from, room;
    RoomEntryScene scene;
} FieldArrival;

void fieldEventLeaveRoom(RoomId from);
void fieldEventCollect(GameState *state, unsigned flag);
bool fieldEventDefeat(GameState *state);
const char *fieldEventLoadRoom(FieldArrival entry, GameState *state, const char *directory, FieldEventAsset open);
const char *fieldEventBeginArrival(FieldArrival entry, FieldEventAsset open);
const char *fieldEventStartRoom(FieldArrival entry, GameState *state, const char *directory, FieldEventAsset open);
unsigned fieldEventChurchFlags(void);
bool fieldEventModal(void);
// An event can change the lens before taking the pose.
bool fieldEventCamera(CameraPose *view, int *projection);
void fieldEventAbandon(int bg);
bool fieldEventLocksFlashlight(void);
bool fieldEventOwnsEntry(void);
bool fieldEventCoversRoom(void);
bool fieldEventTick(unsigned pressed, GameState *state, const FieldEventSounds *sounds, FieldEventResult *result);
void fieldEventDraw(int bg);

#endif
