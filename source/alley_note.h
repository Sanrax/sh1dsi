#ifndef SH1_ALLEY_NOTE_H
#define SH1_ALLEY_NOTE_H

#include "cinematic.h"

enum { SchoolNoteTaken = 147 };
bool alleyNoteStart(SceneOpen open, bool take);
bool alleyNoteScreen(void);
bool alleyNoteSkipping(void);

#endif
