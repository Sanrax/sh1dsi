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
    char label[5];
    uint32_t marks;
} PageInfo;
typedef struct {
    char magic[4];
    uint32_t sheets;
    PageInfo pages[PaperLimit];
    int8_t anchors[56][2];
} MapLayout;
typedef struct { int x, y, yaw; } MapPosition;

enum { MapColors = 192, MapRows = 336, MapColumns = 320,
       AtlasWidth = 128, AtlasRows = 256, MaxMarks = 68 };
typedef struct {
    uint16_t flag;
    int8_t x, y;
    uint8_t u, v, w, h;
} MapMark;
typedef struct {
    uint16_t palette[MapColors];
    uint8_t pixels[MapRows][MapColumns];
    uint8_t ink[MapColors][16];
    MapMark pending[MaxMarks];
    unsigned count;
    uint8_t atlas[AtlasRows][AtlasWidth/2];
} MapArt;

void mapStamp(MapArt *art, const MapMark *mark);
bool mapApplyMarks(MapArt *art, const GameState *state);
bool mapReadSheet(FILE *file, const PageInfo *page, const GameState *pose, MapArt *art);

bool mapLayoutRead(FILE *file, MapLayout *layout);
bool mapOwned(const MapLayout *layout, uint32_t flags, unsigned page);
void mapCollect(GameState *state, PaperPage page);
PaperPage mapRoomPage(RoomId room);
bool mapProject(const MapLayout *layout, const GameState *pose, MapPosition *position);

#endif
