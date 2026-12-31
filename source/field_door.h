#ifndef SH1_FIELD_DOOR_H
#define SH1_FIELD_DOOR_H
#include "field_event.h"

bool fieldDoorLoadNotices(FILE *file);
bool fieldDoorLevin(FieldEventAsset open);
bool fieldDoorInspect(FieldEventAsset open, GameState *state, FieldInteraction *response);
bool fieldDoorUseKey(FieldEventAsset open, ItemId key, FieldInteraction *response);
bool fieldDoorBlocks(FieldEventAsset open, RoomExit exit, GameState *state, FieldInteraction *response);
#endif
