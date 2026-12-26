#ifndef SH1_CAFE_H
#define SH1_CAFE_H

#include "cinematic.h"
#include "game_state.h"

bool cafeStart(SceneOpen open);
bool cafeActive(void);
void cafeDraw(unsigned fog, unsigned color);

void cafeWindowRestore(GameState *state);
bool cafeExterior(void);
bool cafeBroken(void);
bool cafeStartAttack(SceneOpen open);
bool cafeStartDeath(SceneOpen open);
bool cafeWindowLoad(SceneOpen open);
void cafeWindowTick(GameState *state);
void cafeWindowDraw(unsigned fog, unsigned color);
void cafeWindowUnload(void);

#endif
