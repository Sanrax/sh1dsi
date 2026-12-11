#ifndef SH1_CHURCH_BELL_H
#define SH1_CHURCH_BELL_H

#include <stdbool.h>
#include <stdio.h>

enum { ChurchBellReturnFade = 24 };
struct CameraPose;
bool churchBellLoadAudio(FILE *file);
bool churchBellHasAudio(void);
void churchBellUnloadAudio(void);
void churchBellCancel(void);
void churchBellUpdateAudio(void);
bool churchBellStart(FILE *file);
bool churchBellActive(void);
bool churchBellView(struct CameraPose *view);
bool churchBellMapActive(void);
bool churchBellMarked(void);
void churchBellRestore(bool marked);
void churchBellTick(unsigned pressed);
void churchBellDraw(int bg);

#endif
