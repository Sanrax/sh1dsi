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

void sectorStreamClose(SectorStream *s)
{
    if (s->file) fclose(s->file);
    sectorIndexRelease(&s->index);
    free(s->buffer);
    *s = (SectorStream){0};
}

long sectorStreamOpen(SectorStream *s, FILE *file, long bytes, int x, int z, bool multiple)
{
    *s = (SectorStream){.file = file, .pending = NoSector};
    if (!sectorIndexLoad(&s->index, file, bytes) || (!multiple && s->index.count != 1))
        return -1;
    unsigned active = sectorIndexFind(&s->index, x, z);
    if (active == NoSector) return -1;
    sectorIndexActivate(&s->index, active);
    const WorldSector *first = &s->index.sectors[active];
    if (ftell(file) != (long)first->offset && fseek(file, first->offset, SEEK_SET)) return -1;
    return first->offset+first->size;
}

int sectorStreamRead(SectorStream *s, int x, int z)
{
    if (!s->file || s->index.active >= s->index.count) return -1;
    int dx = s->havePosition ? x-s->previousX : 0;
    int dz = s->havePosition ? z-s->previousZ : 0;
    s->previousX = x;
    s->previousZ = z;
    s->havePosition = true;
    if (dx || dz) {
        s->directionX = dx;
        s->directionZ = dz;
        s->idle = 0;
    } else if (++s->idle >= 4) {
        s->directionX = s->directionZ = 0;
        s->idle = 4;
    }

    int margin;
    unsigned next = sectorIndexNeighbor(&s->index, x, z, &margin);
    int activeMargin = sectorMargin(&s->index.sectors[s->index.active], x, z);
    if (next == NoSector && activeMargin < 0) {
        // Scripted warps can land beyond all of the loaded sector's neighbors.
        next = sectorIndexFind(&s->index, x, z);
        if (next != NoSector) margin = sectorMargin(&s->index.sectors[next], x, z);
    }
    int threshold = activeMargin < 2*4096 ? 0 : 4*4096;
    bool canSwitch = next != NoSector && margin > activeMargin+threshold;
    dx = s->directionX;
    dz = s->directionZ;
    if (!canSwitch && (dx || dz)) {
        // Look ahead along actual movement and keep the current collision
        // active until the player enters the adjoining sector.
        int size = abs(dx) > abs(dz) ? abs(dx) : abs(dz);
        if (size <= 1024) {
            int aheadX = x+dx*(8*4096)/size, aheadZ = z+dz*(8*4096)/size;
            int predictedMargin;
            unsigned predicted = sectorIndexNeighbor(&s->index, aheadX, aheadZ, &predictedMargin);
            if (predicted != NoSector &&
                predictedMargin >= sectorMargin(&s->index.sectors[s->index.active], aheadX, aheadZ)) {
                next = predicted;
                margin = sectorMargin(&s->index.sectors[next], x, z);
            }
        }
    }
    if (next == NoSector || margin+8*4096 < activeMargin) return 0;
    const WorldSector *target = &s->index.sectors[next];
    if (next != s->pending) {
        uint8_t *buffer = realloc(s->buffer, target->size);
        if (!buffer) return -1;
        s->buffer = buffer;
        if (fseek(s->file, target->offset, SEEK_SET)) return -1;
        s->read = 0;
        s->pending = next;
    }
    unsigned n = target->size-s->read;
    if (n) {
        if (n > 8192) n = 8192;
        if (fread(s->buffer+s->read, 1, n, s->file) != n) return -1;
        s->read += n;
    }
    if (!canSwitch || s->read != target->size) return 0;
    return 1;
}
