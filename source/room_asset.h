#ifndef SH1_ROOM_ASSET_H
#define SH1_ROOM_ASSET_H
#include "room_catalog.h"
#include "room_contract.h"

// Each SHS2 sector starts a fresh payload. Section ends are relative to
// that start, so a prefetched block needs no file offsets or relocation.
typedef struct {
    char magic[4];
    uint16_t pages, batches;
    uint32_t textureBytes, paletteBytes;
    uint8_t room, flags;
    uint16_t pageSplit;
    int32_t originX, originZ; // IPD center, Q8.
    uint8_t resource, scenePages;
    uint16_t bankDKiB;
    uint32_t end[RoomSectionCount];
} RoomHeader;

typedef struct {
    uint32_t offset;
    uint16_t width, firstPalette;
    uint32_t palettes;
} Page;

typedef struct {
    uint32_t sceneBytes, bankSplit, itemOffset;
    RoomOrigin origin;
} RoomLayout;

typedef struct {
    uint8_t kind, mode;
    uint16_t argument;
    int16_t pivot[3];
} PropRecord;

bool roomAssetProps(RoomInput *input, PropRecord props[RoomPropLimit], uint16_t *count);
bool roomAssetRead(RoomInput *input, RoomId room, long bytes, RoomHeader *header,
                   Page pages[RoomPageLimit], RoomLayout *layout);
bool roomAssetResources(FILE *file, unsigned resource, const Page *atlas, unsigned itemOffset);
#endif
