#ifndef SH1_GAME_MENU_H
#define SH1_GAME_MENU_H

#include "game_state.h"

typedef enum { LaunchFailed, LaunchNew, LaunchSaved } LaunchAction;

LaunchAction titleMenu(const char *dir, int bg, bool coldBoot, GameState *point);

#endif
