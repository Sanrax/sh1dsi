#ifndef SH1_ARENA_H
#define SH1_ARENA_H

#include <stdbool.h>
#include <stdio.h>

bool arenaLoadLift(FILE *file);
bool arenaLoad(FILE *file);
void arenaUnloadLift(void);
void arenaUnload(void);
bool arenaStartLift(void);
bool arenaLiftActive(void);
bool arenaTickLift(void);
int arenaLiftDepth(void);
int arenaLiftBrightness(void);
int arenaLiftProjection(void);
int arenaLiftBorder(void);
void arenaEnter(bool skip);
void arenaPlayDeath(void);
bool arenaIntroActive(void);
void arenaTick(bool skip);
bool arenaTickVictory(void);
bool arenaCleared(void);
void arenaRestore(bool cleared);
int arenaLight(void);
int arenaCameraBlend(void);
bool arenaSearchAvailable(void);
int arenaPropAngle(bool sphere);
void arenaDrawFire(unsigned texture, unsigned palette);

#endif
