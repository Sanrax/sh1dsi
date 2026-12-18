#ifndef SH1_OPENING_H
#define SH1_OPENING_H

#include "cinematic.h"
#include "game_state.h"

bool openingStart(SceneOpen open);
void openingStopAmbience(void);
void openingWake(GameState *state);
const Cinematic *openingInspect(const GameState *state);
bool openingInsideEdge(const GameState *state, unsigned index);
bool openingInsideBox(const GameState *state, unsigned index);
unsigned openingSceneFlag(void);
int openingFootstepRoute(const GameState *state, bool action);
bool openingStartFootsteps(SceneOpen open, unsigned route, const GameState *state);
unsigned openingChasePoint(GameState *state);
bool openingRedirect(SceneOpen open, const GameState *state, unsigned index);
bool openingGateReminder(SceneOpen open);
void openingAlleyTick(const GameState *state);

#endif
