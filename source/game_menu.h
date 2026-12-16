#ifndef SH1_GAME_MENU_H
#define SH1_GAME_MENU_H

#include "game_state.h"
#include "field_audio.h"

typedef enum { LaunchFailed, LaunchNew, LaunchQuick, LaunchSaved } LaunchAction;

LaunchAction titleMenu(const char *dir, int bg, FieldAudioOpen bootAssets, GameState *point);

#endif
