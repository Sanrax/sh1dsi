#ifndef SH1_DAHLIA_H
#define SH1_DAHLIA_H
#include "player.h"

enum { DahliaReturnFade = 24 };

// Keep the voices file open on success so the ARM9 can prefetch each cue.
bool dahliaStart(FILE *scene, FILE *voices);
bool dahliaActive(void);
void dahliaCancel(void);
bool dahliaTick(bool skip, void (*doorSound)(bool closing));
CameraPose dahliaView(void);
int dahliaProjection(void);
void dahliaDraw(unsigned fog, unsigned color);
void dahliaDrawSubtitle(int bg);
bool dahliaFlaurosPlaced(void);
#endif
