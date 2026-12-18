#ifndef SH1_FIELD_MESSAGE_H
#define SH1_FIELD_MESSAGE_H

#include "field_event.h"

bool fieldMessageLoad(const char *asset, FieldEventAsset open);
bool fieldMessageInspect(FieldEventAsset open, const GameState *state, FieldInteraction *result);

#endif
