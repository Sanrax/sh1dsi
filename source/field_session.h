#ifndef SH1_FIELD_SESSION_H
#define SH1_FIELD_SESSION_H

#include "field_event.h"

// The caller ends the session on any failed entry, including a partial load.
const char *fieldSessionEnter(EntryReason reason, RoomExit exit, const char *assetDir, FieldEventAsset openAsset);
void fieldSessionEnd(int bg);
extern const FieldEventSounds fieldSessionSounds;
void fieldSessionUpdateAudio(void);

#endif
