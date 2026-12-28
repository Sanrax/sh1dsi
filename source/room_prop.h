#ifndef SH1_ROOM_PROP_H
#define SH1_ROOM_PROP_H

#include "room.h"

enum { PropX, PropY, PropZ };
typedef struct {
    // Vertex units in the DS room basis. Rotate around pivot, then translate.
    int pivot[3], shift[3];
    int angle; // 32768 units per turn
    unsigned axis;
    int16_t pitch, yaw; // Mount orientation before local spin.
} PropPose;

typedef struct {
    int x, y, z; // World Q8, as stored by func_80064F04.
    uint16_t radius; // Q12 metres
    bool flame;
} PropGlow;

const PropGlow *roomPropGlow(unsigned kind);
void roomPropTick(void);
bool roomPropPose(unsigned kind, unsigned argument, const Medallion *medal, RoomOrigin origin, int scale, PropPose *pose);

#endif
