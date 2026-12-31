#ifndef SH1_TOWN_NOTE_H
#define SH1_TOWN_NOTE_H

#include "cinematic.h"

enum { SchoolNoteTaken = 147, DoghouseNoteTaken = 148, HouseKeyTaken = 149 };
typedef enum { SchoolNote, Sketchbook, DoghouseNote, Kennel, WallKeyMap } TownInspection;
bool townNoteStart(SceneOpen open, TownInspection action);
bool townNoteScreen(void);
bool townLocksStart(SceneOpen open);
bool townLocksVisible(void);
bool townEclipseStart(SceneOpen open);
bool townNoteFadesOnReturn(void);

#endif
