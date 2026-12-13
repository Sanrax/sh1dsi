#ifndef SH1_PAPER_MAP_H
#define SH1_PAPER_MAP_H

#include "game_state.h"
#include <stdio.h>

typedef enum { MapFailed, MapBack, MapStatus, MapExit, MapLive } MapResult;
MapResult paperMapShow(FILE *file, const char *dir, const GameState *pose, bool resumeLive);
bool paperMapActive(void);
void paperMapClose(void);
MapResult paperMapInput(unsigned down);
void paperMapTrack(const GameState *pose);

#endif
