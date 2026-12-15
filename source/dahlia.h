#ifndef SH1_DAHLIA_H
#define SH1_DAHLIA_H
#include "player.h"
#include "cinematic.h"

enum { DahliaReturnFade = 24 };

bool dahliaStart(SceneOpen open);
bool dahliaActive(void);
void dahliaDraw(unsigned fog, unsigned color);
bool dahliaFlaurosPlaced(void);
#endif
