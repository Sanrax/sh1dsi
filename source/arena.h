#ifndef SH1_ARENA_H
#define SH1_ARENA_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

extern const struct CameraPose arenaIntroView;
extern uint32_t arenaRandomState;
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
void arenaEnter(bool skip);
void arenaPlayDeath(void);
bool arenaIntroActive(void);
void arenaTick(bool skip);
bool arenaTickVictory(void);
bool arenaCleared(void);
int arenaLight(void);
int arenaPropAngle(bool sphere);
void arenaDrawFire(unsigned texture, unsigned palette);

#endif
