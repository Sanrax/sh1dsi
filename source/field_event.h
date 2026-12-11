#ifndef SH1_FIELD_EVENT_H
#define SH1_FIELD_EVENT_H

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
    bool churchSceneFinished, arenaVictory, audioError;
} FieldEventResult;

bool fieldEventActive(void);
void fieldEventAbandon(int bg);
bool fieldEventLocksFlashlight(void);
bool fieldEventOwnsEntry(void);
bool fieldEventTick(unsigned pressed, uint32_t ticks, const FieldEventSounds *sounds, FieldEventResult *result);
bool fieldEventDraw(int bg);
int fieldEventBorder(void);

#endif
