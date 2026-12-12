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
    SchoolRoom destination;
    unsigned fade;
    bool changed, resetClock, revealRoom, blackout;
    bool clearOverlay, arenaVictory, audioError;
} FieldEventResult;

typedef struct {
    const char *error;
    bool handled, changed, resetClock;
} FieldInteraction;

typedef FILE *(*FieldEventAsset)(const char *name);

bool fieldEventLoadInteractions(FILE *file);
FieldInteraction fieldEventInteract(const char *directory, ItemId item);

// Prepare resources before positioning Harry, then start the arrival scene.
const char *fieldEventPrepareArrival(SchoolRoom from, SchoolRoom next, const char *directory);
const char *fieldEventBeginArrival(SchoolRoom from, SchoolRoom next, const char *directory, FieldEventAsset open, bool inspector);
const char *fieldEventStartBoilerReturn(FieldEventAsset open);
const char *fieldEventStartRoom(SchoolRoom room, bool arrival, FieldEventAsset open);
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
