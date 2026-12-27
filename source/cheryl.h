#ifndef SH1_CHERYL_H
#define SH1_CHERYL_H

#include "cinematic.h"
#include "game_state.h"

bool cherylLoad(SceneOpen open);
void cherylUnload(void);
bool cherylStart(SceneOpen open);
unsigned cherylSceneFlag(GameState *hero);
void cherylChaseTick(GameState *state);
bool cherylEnterAlley(const GameState *state, bool side);
void cherylDraw(unsigned fog, unsigned color);

#endif
