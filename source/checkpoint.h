#ifndef SH1_CHECKPOINT_H
#define SH1_CHECKPOINT_H
#include "game_state.h"
#include "settings.h"

enum { SaveSlots = 11 };
typedef enum { SlotEmpty, SlotReady, SlotObsolete, SlotDamaged, SlotUnavailable } SlotState;
const char *checkpointLocation(const GameState *state);
int checkpointLatest(const char *dir, GameState *out);
SlotState checkpointRead(const char *dir, unsigned slot, GameState *out);
// Prepare a fresh notebook entry only after an ending and ranking.
bool checkpointNextFear(GameState *state, unsigned ending, unsigned score, unsigned optionsEndings);
bool checkpointWrite(const char *dir, unsigned slot, const GameState *state);

SlotState settingsRead(const char *dir, Settings *out);
bool settingsWrite(const char *dir, const Settings *settings);
#endif
