#include "sector_index.h"
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(WorldSector) == 24, "sector index layout");

int sectorMargin(const WorldSector *sector, int x, int z)
{
    int west = x-sector->minX, east = sector->maxX-x;
    int south = z-sector->minZ, north = sector->maxZ-z;
    int spanX = west < east ? west : east;
    int spanZ = south < north ? south : north;
    return spanX < spanZ ? spanX : spanZ;
}

static bool validSector(const WorldSector *sector)
{
    int64_t width = (int64_t)sector->maxX-sector->minX, depth = (int64_t)sector->maxZ-sector->minZ;
    bool shape = (width == 40*4096 && (depth == 40*4096 || depth == 80*4096)) ||
                 (width == 80*4096 && depth == 40*4096);
    return shape && sector->minX >= -1024*4096 && sector->minZ >= -1024*4096 &&
           sector->maxX <= 1024*4096 && sector->maxZ <= 1024*4096;
}

void sectorIndexRelease(SectorIndex *index)
{
    free(index->sectors);
    free(index->neighbors);
    *index = (SectorIndex){.active = NoSector};
}

bool sectorIndexLoad(SectorIndex *index, FILE *file, long fileBytes)
{
    sectorIndexRelease(index);
    struct { char magic[4]; uint32_t count; } header;
    if (fileBytes < (long)sizeof header || fread(&header, sizeof header, 1, file) != 1 ||
        memcmp(header.magic, "SHST", 4) || !header.count || header.count >= NoSector ||
        header.count > ((uint32_t)fileBytes-sizeof header)/(sizeof(WorldSector)+1))
        return false;
    WorldSector *sectors = malloc(header.count*sizeof *sectors);
    uint16_t *neighbors = malloc(header.count*sizeof *neighbors);
    bool valid = sectors && neighbors && fread(sectors, sizeof *sectors, header.count, file) == header.count;
    uint32_t offset = sizeof header+header.count*sizeof *sectors;
    for (unsigned i = 0; valid && i < header.count; i++) {
        WorldSector *s = &sectors[i];
        valid = s->offset == offset && s->size && s->size <= 512*1024 &&
                s->size <= (uint32_t)fileBytes-offset && validSector(s);
        if (valid) offset += s->size;
    }
    if (!valid || offset != (uint32_t)fileBytes) {
        free(neighbors);
        free(sectors);
        return false;
    }
    *index = (SectorIndex){.sectors = sectors, .neighbors = neighbors, .count = header.count, .active = NoSector};
    return true;
}

void sectorIndexActivate(SectorIndex *index, unsigned active)
{
    const WorldSector *current = &index->sectors[active];
    index->active = active;
    index->neighborCount = 0;
    for (unsigned i = 0; i < index->count; i++) {
        const WorldSector *other = &index->sectors[i];
        if (i != active && current->minX <= other->maxX && other->minX <= current->maxX &&
            current->minZ <= other->maxZ && other->minZ <= current->maxZ)
            index->neighbors[index->neighborCount++] = i;
    }
}

unsigned sectorIndexFind(const SectorIndex *index, int x, int z)
{
    unsigned best = NoSector;
    int margin = -1;
    for (unsigned i = 0; i < index->count; i++) {
        int d = sectorMargin(&index->sectors[i], x, z);
        if (d > margin) {
            best = i;
            margin = d;
        }
    }
    return best;
}

unsigned sectorIndexNeighbor(const SectorIndex *index, int x, int z, int *margin)
{
    unsigned best = NoSector;
    *margin = -1;
    for (unsigned i = 0; i < index->neighborCount; i++) {
        unsigned sector = index->neighbors[i];
        int d = sectorMargin(&index->sectors[sector], x, z);
        if (d > *margin) {
            best = sector;
            *margin = d;
        }
    }
    return best;
}
