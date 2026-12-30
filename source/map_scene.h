#ifndef SH1_MAP_SCENE_H
#define SH1_MAP_SCENE_H

#include "map_layout.h"

// PaperMap_DrawScaled uses Q12 source scale and a 320x240 scroll origin.
// The expanding frame uses the interlaced 320x480 coordinate system.
typedef struct { int x, y, width, height; } MapBox;
typedef struct { int x, y, scale; } MapViewport;

bool mapSceneLoad(FILE *file, PaperPage page, const GameState *state, unsigned mark);
void mapSceneZoom(int bg, int x, int y, unsigned age, unsigned shade);
void mapSceneDraw(int bg, MapViewport view, const MapBox *target, int progress, unsigned shade);
void mapSceneRelease(void);

#endif
