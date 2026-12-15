#ifndef SH1_ROOM_PICKER_H
#define SH1_ROOM_PICKER_H

#include "room.h"

typedef struct { RoomId room, from; bool replay; } RoomSelection;

bool roomPicker(RoomId current, RoomSelection *selected);
bool playerSelectRoom(RoomId from);

#endif
