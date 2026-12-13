#ifndef SH1_CHECKPOINT_H
#define SH1_CHECKPOINT_H
#include "game_state.h"
#include "settings.h"

enum { SaveSlots = 11 };
typedef enum { SlotEmpty, SlotReady, SlotObsolete, SlotDamaged, SlotUnavailable } SlotState;
int checkpointLatest(const char *dir, GameState *out);
SlotState checkpointRead(const char *dir, unsigned slot, GameState *out);
bool checkpointWrite(const char *dir, unsigned slot, const GameState *state);

SlotState settingsRead(const char *dir, Settings *out);
bool settingsWrite(const char *dir, const Settings *settings);
#endif
