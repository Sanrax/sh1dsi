#ifndef SH1_MUSIC_H
#define SH1_MUSIC_H

#include "field_audio.h"
#include "map_overlay.h"
#include "game_state.h"

bool musicInit(FieldAudioOpen open);
bool musicSelect(MapOverlay overlay, FieldAudioOpen open);
bool musicSelectSong(unsigned song, FieldAudioOpen open);
bool fieldMusicSelect(MapOverlay overlay, const GameState *state, FieldAudioOpen open);
void musicStop(void);
unsigned musicRoomMask(unsigned room);
void musicTarget(unsigned layers, unsigned speed, unsigned duck);
void musicUpdate(bool menu);
void fieldMusicUpdate(const GameState *state, bool piano, bool menu);

#endif
