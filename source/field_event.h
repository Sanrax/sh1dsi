#ifndef SH1_FIELD_EVENT_H
#define SH1_FIELD_EVENT_H

#include "inventory.h"
#include "room.h"
#include "valve.h"

typedef struct {
    void (*churchDoor)(bool closing);
    void (*drainBall)(void);
    void (*valve)(ValveSound sound);
    void (*slot)(bool unlocked);
} FieldEventSounds;

typedef struct {
    RoomId destination;
    unsigned fade;
    bool changed, resetClock, revealRoom, blackout;
    bool clearOverlay, arenaVictory, audioError;
} FieldEventResult;

typedef struct {
    const char *error;
    unsigned fade, townFlags;
    bool handled, changed, resetClock, notebook;
} FieldInteraction;

typedef FILE *(*FieldEventAsset)(const char *name);

bool fieldEventLoadInteractions(FILE *file);
bool fieldEventFacingHand(void);
FieldInteraction fieldEventTrigger(void);
FieldInteraction fieldEventInspect(const char *directory, TowerPoint tower);
// ItemNone selects the contextual shortcut, never an arbitrary inventory slot.
FieldInteraction fieldEventUse(const char *directory, ItemId item, void (*towerSound)(bool),
                               bool (*doorKey)(ItemId));

// Prepare resources before positioning Harry, then start the arrival scene.
void fieldEventLeaveRoom(RoomId from);
const char *fieldEventPrepareArrival(RoomId from, RoomId next, const char *directory, FieldEventAsset open);
const char *fieldEventBeginArrival(RoomId from, RoomId next, const char *directory, FieldEventAsset open, bool inspector);
const char *fieldEventStartBoilerReturn(FieldEventAsset open);
const char *fieldEventStartRoom(RoomId room, bool arrival, FieldEventAsset open);
unsigned fieldEventChurchFlags(void);
void fieldEventRestoreChurch(unsigned flags);
bool fieldEventActive(void);
void fieldEventAbandon(int bg);
bool fieldEventLocksFlashlight(void);
bool fieldEventOwnsEntry(void);
bool fieldEventTick(unsigned pressed, uint32_t ticks, const FieldEventSounds *sounds, FieldEventResult *result);
bool fieldEventDraw(int bg);
int fieldEventBorder(void);

#endif
