#ifndef SH1_DRAWBRIDGE_H
#define SH1_DRAWBRIDGE_H
#include <stdbool.h>
#include <stdio.h>

bool drawbridgeLoad(FILE *file);
void drawbridgeUnload(void);
void drawbridgeRestore(unsigned flags);
unsigned drawbridgeFlags(void);
bool drawbridgeLowered(void);
int drawbridgeAngle(void);
bool drawbridgeStart(bool useKey);
bool drawbridgeActive(void);
void drawbridgeTick(unsigned pressed);
void drawbridgeDrawPrompt(int bg);
#endif
