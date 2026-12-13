#ifndef SH1_GAME_MENU_H
#define SH1_GAME_MENU_H

#include "game_state.h"

typedef enum { LaunchFailed, LaunchNew, LaunchSaved } LaunchAction;
typedef enum { PauseResume, PauseInventory, PauseMap, PauseOptions, PauseTitle, PauseFailed } PauseAction;

LaunchAction titleMenu(const char *dir, int bg, bool coldBoot, GameState *point);
PauseAction pauseMenu(const char *dir);

#endif
