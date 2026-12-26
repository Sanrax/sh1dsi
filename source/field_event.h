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

bool fieldEventLoadInteractions(FILE *file);
bool fieldEventFacingHand(void);
FieldInteraction fieldEventInteract(const char *directory, FieldEventAsset open, GameState *state,
                                    unsigned pressed, bool pianoSolved);
// ItemNone selects the contextual shortcut, never an arbitrary inventory slot.
FieldInteraction fieldEventUse(const char *directory, FieldEventAsset open, ItemId item);

// Prepare resources before positioning Harry, then start the arrival scene.
void fieldEventLeaveRoom(RoomId from);
void fieldEventCollect(GameState *state, unsigned flag);
bool fieldEventDefeat(GameState *state);
const char *fieldEventPrepareArrival(RoomId from, RoomId next, const char *directory, FieldEventAsset open);
const char *fieldEventBeginArrival(RoomId from, RoomId next, const char *directory, FieldEventAsset open, bool inspector);
const char *fieldEventStartRoom(RoomId room, RoomId from, GameState *state,
                                const char *directory, FieldEventAsset open);
unsigned fieldEventChurchFlags(void);
void fieldEventRestoreChurch(unsigned flags);
bool fieldEventActive(void);
void fieldEventAbandon(int bg);
bool fieldEventLocksFlashlight(void);
bool fieldEventOwnsEntry(void);
bool fieldEventTick(unsigned pressed, GameState *state, const FieldEventSounds *sounds, FieldEventResult *result);
bool fieldEventDraw(int bg);

#endif
