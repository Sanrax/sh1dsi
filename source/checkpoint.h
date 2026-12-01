#ifndef SH1_CHECKPOINT_H
#define SH1_CHECKPOINT_H
#include "game_state.h"

enum { SaveSlots = 11 };
typedef enum { SlotEmpty, SlotReady, SlotObsolete, SlotDamaged, SlotUnavailable } SlotState;
SlotState checkpointRead(const char *dir, unsigned slot, GameState *out);
bool checkpointWrite(const char *dir, unsigned slot, const GameState *state);

#endif
