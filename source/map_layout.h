#ifndef SH1_MAP_LAYOUT_H
#define SH1_MAP_LAYOUT_H

#include "room.h"
#include "game_state.h"

// Original paperMapIdx values. Floor links and background IDs come from BODYPROG.
typedef enum {
    PaperNone, PaperTown, PaperBasement = 5, PaperGround, PaperUpper, PaperRoof,
    PaperAltBasement, PaperAltGround, PaperAltUpper, PaperAltRoof, PaperUnavailable = 24, PaperLimit = PaperUnavailable
} PaperPage;
typedef struct {
    uint8_t sheet, above, below;
    char label[9];
} PageInfo;
typedef struct {
    char magic[4];
    uint32_t sheets;
    PageInfo pages[PaperLimit];
    int8_t anchors[56][2];
} MapLayout;
typedef struct { int x, y, yaw; } MapPosition;

bool mapLayoutRead(FILE *file, MapLayout *layout);
bool mapOwned(const MapLayout *layout, uint32_t flags, unsigned page);
void mapCollect(GameState *state, PaperPage page);
PaperPage mapRoomPage(RoomId room);
bool mapProject(const MapLayout *layout, const GameState *pose, MapPosition *position);

#endif
