#ifndef SH1_ROOM_PICKER_H
#define SH1_ROOM_PICKER_H

#include "room.h"

typedef struct { SchoolRoom room, from; } RoomSelection;

bool roomPicker(SchoolRoom current, RoomSelection *selected);
bool playerSelectRoom(SchoolRoom from);

#endif
