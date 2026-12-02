#ifndef SH1_SECTOR_INDEX_H
#define SH1_SECTOR_INDEX_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    int32_t minX, minZ, maxX, maxZ; // Q12 playable rectangle.
    uint32_t offset, size;
} WorldSector;

enum { NoSector = UINT16_MAX };
typedef struct {
    WorldSector *sectors;
    uint16_t *neighbors;
    unsigned count, neighborCount, active;
} SectorIndex;

bool sectorIndexLoad(SectorIndex *index, FILE *file, long fileBytes);
void sectorIndexRelease(SectorIndex *index);
void sectorIndexActivate(SectorIndex *index, unsigned active);
unsigned sectorIndexFind(const SectorIndex *index, int x, int z);
unsigned sectorIndexNeighbor(const SectorIndex *index, int x, int z, int *margin);
int sectorMargin(const WorldSector *sector, int x, int z);

#endif
