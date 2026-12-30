#ifndef SH1_CAFE_EXIT_H
#define SH1_CAFE_EXIT_H
#include "cinematic.h"

enum { CafeExitSeen = 146 };
bool cafeExitStart(SceneOpen open);
bool cafeExitActive(void);
bool cafeExitMapActive(void);
#endif
