#ifndef SH1_SECTOR_INDEX_H
#define SH1_SECTOR_INDEX_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    int32_t minX, minZ, maxX, maxZ; // Q12 playable rectangle.
    uint32_t offset, size, checksum;
} WorldSector;

enum { NoSector = UINT16_MAX };
typedef struct {
    WorldSector *sectors;
    uint16_t *neighbors;
    unsigned count, neighborCount, active;
} SectorIndex;

bool sectorIndexLoad(SectorIndex *index, FILE *file, long fileBytes);
void sectorIndexRelease(SectorIndex *index);
bool sectorIndexActivate(SectorIndex *index, unsigned active);
unsigned sectorIndexFind(const SectorIndex *index, int x, int z);
unsigned sectorIndexNeighbor(const SectorIndex *index, int x, int z, int *margin);
int sectorMargin(const WorldSector *sector, int x, int z);

typedef struct {
    SectorIndex index;
    FILE *file;
    uint8_t *buffer;
    unsigned pending, read, idle, capacity, retries;
    uint32_t checksum;
    int previousX, previousZ, directionX, directionZ;
    bool havePosition;
} SectorStream;

// Open takes ownership even on failure. Close before opening another stream.
// Stage and check the first payload before any VRAM or collision changes.
bool sectorStreamOpen(SectorStream *stream, FILE *file, long bytes, int x, int z, bool multiple);
void sectorStreamClose(SectorStream *stream);
// -1 on error, 0 while pending, 1 when the caller can decode and activate.
int sectorStreamFocus(SectorStream *stream, int x, int z);
int sectorStreamRead(SectorStream *stream, int x, int z);

#endif
