#ifndef SH1_ALLEY_H
#define SH1_ALLEY_H

#include "cinematic.h"
#include "game_state.h"
#include "room.h"

bool alleyEnter(RoomId room, RoomId from, SceneOpen open);
const Cinematic *alleyTrigger(GameState *state, bool action);
unsigned alleySceneFlag(GameState *state);

#endif
