#include "room_contract.h"
#include "sector_index.h"
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(WorldSector) == 28, "sector index layout");

enum { Block = 512, Page = 8192, MaxPages = 4, RetryLimit = 2 };

static unsigned padded(unsigned bytes)
{
    return (bytes+Block-1) & ~(Block-1);
}

// Incremental Adler-32, matching zlib.adler32 in the converter. Reduce
// every 4096 bytes so even a page of 0xff fits in unsigned 32-bit sums.
static uint32_t updateChecksum(uint32_t previous, const uint8_t *bytes, unsigned count)
{
    unsigned a = previous & 65535, b = previous >> 16;
    while (count) {
        unsigned n = count > 4096 ? 4096 : count;
        count -= n;
        for (unsigned i = 0; i < n; i++) {
            a += *bytes++;
            b += a;
        }
        a %= 65521;
        b %= 65521;
    }
    return (b << 16) | a;
}

int sectorMargin(const WorldSector *sector, int x, int z)
{
    int west = x-sector->minX, east = sector->maxX-x;
    int south = z-sector->minZ, north = sector->maxZ-z;
    int spanX = west < east ? west : east;
    int spanZ = south < north ? south : north;
    return spanX < spanZ ? spanX : spanZ;
}

static bool junction(const WorldSector *sector)
{
    return sector->maxX-sector->minX == 20*4096 && sector->maxZ-sector->minZ == 20*4096;
}

// WorldMap_NextChunkLoadCheck uses a 4.5 m guard near a pending IPD.
// When the path crosses both guard strips at once, stream the four
// adjoining IPDs together. Project only within the 16 m view.
static bool approachingJunction(const WorldSector *sector, int x, int z, int dx, int dz)
{
    if (!junction(sector)) return false;
    int rx = sector->minX+10*4096-x, rz = sector->minZ+10*4096-z;
    if (abs(rx) > 16*4096 || abs(rz) > 16*4096 || rx*dx+rz*dz <= 0) return false;
    return abs(rx*dz-rz*dx) <= (abs(dx)+abs(dz))*18432;
}

static bool validSector(const WorldSector *sector)
{
    int64_t width = (int64_t)sector->maxX-sector->minX, depth = (int64_t)sector->maxZ-sector->minZ;
    bool shape = (width == 20*4096 && depth == 20*4096) ||
                 (width == 40*4096 && (depth == 40*4096 || depth == 80*4096)) ||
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
        memcmp(header.magic, "SHS2", 4) || !header.count || header.count >= NoSector ||
        header.count > ((uint32_t)fileBytes-sizeof header)/(sizeof(WorldSector)+1))
        return false;
    WorldSector *sectors = malloc(header.count*sizeof *sectors);
    uint16_t *neighbors = malloc(header.count*sizeof *neighbors);
    bool valid = sectors && neighbors && fread(sectors, sizeof *sectors, header.count, file) == header.count;
    uint32_t offset = padded(sizeof header+header.count*sizeof *sectors);
    for (unsigned i = 0; valid && i < header.count; i++) {
        WorldSector *s = &sectors[i];
        valid = s->offset == offset && s->size && s->size <= SectorByteLimit &&
                offset <= (uint32_t)fileBytes && padded(s->size) <= (uint32_t)fileBytes-offset &&
                validSector(s);
        if (valid) offset += padded(s->size);
    }
    if (!valid || offset != (uint32_t)fileBytes) {
        free(neighbors);
        free(sectors);
        return false;
    }
    *index = (SectorIndex){.sectors = sectors, .neighbors = neighbors, .count = header.count, .active = NoSector};
    return true;
}

bool sectorIndexActivate(SectorIndex *index, unsigned active)
{
    if (active >= index->count) return false;
    const WorldSector *current = &index->sectors[active];
    index->active = active;
    index->neighborCount = 0;
    for (unsigned i = 0; i < index->count; i++) {
        const WorldSector *other = &index->sectors[i];
        if (i != active && current->minX <= other->maxX && other->minX <= current->maxX &&
            current->minZ <= other->maxZ && other->minZ <= current->maxZ)
            index->neighbors[index->neighborCount++] = i;
    }
    return true;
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

static int readSector(SectorStream *s, unsigned next, bool canSwitch, int size, int activeMargin)
{
    const WorldSector *target = &s->index.sectors[next];
    if (next != s->pending) {
        unsigned required = padded(target->size);
        if (s->capacity < required) {
            free(s->buffer);
            s->buffer = aligned_alloc(32, required);
            if (!s->buffer) return -1;
            s->capacity = required;
        }
        s->read = s->retries = 0;
        s->pending = next;
    }
    if (!s->read) {
        clearerr(s->file);
        if (fseek(s->file, target->offset, SEEK_SET))
            return ++s->retries > RetryLimit ? -1 : 0;
        s->checksum = 1;
    }
    unsigned n = target->size-s->read;
    if (n) {
        // The DSi advances up to four simulation ticks between reads.
        // Spread the remaining 8 KiB pages over the approach, finishing
        // before the 2 m switch threshold and the run obstacle probes.
        unsigned pages = 1;
        if ((canSwitch || junction(target)) && size && size <= 4096) {
            int distance = activeMargin-2*4096;
            unsigned frames = distance > size ? distance/size : 1;
            unsigned remaining = (n+Page-1)/Page;
            pages = (remaining+frames-1)/frames;
            if (pages > MaxPages) pages = MaxPages;
        }
        // Match the movie reader's aligned 8 KiB transfers. A full
        // fread count alone cannot detect stale bytes from a flashcart.
        for (unsigned page = 0; page < pages && n; page++) {
            unsigned take = n < Page ? n : Page;
            uint8_t *dest = s->buffer+s->read;
            if (fread(dest, 1, padded(take), s->file) != padded(take)) {
                s->read = 0;
                return ++s->retries > RetryLimit ? -1 : 0;
            }
            s->checksum = updateChecksum(s->checksum, dest, take);
            s->read += take;
            n -= take;
        }
        if (n) return 0;
        if (s->checksum != target->checksum) {
            s->read = 0;
            return ++s->retries > RetryLimit ? -1 : 0;
        }
    }
    return canSwitch;
}

bool sectorStreamOpen(SectorStream *s, FILE *file, long bytes, int x, int z, bool multiple)
{
    *s = (SectorStream){.file = file, .pending = NoSector};
    if (!sectorIndexLoad(&s->index, file, bytes) || (!multiple && s->index.count != 1))
        return false;
    unsigned active = sectorIndexFind(&s->index, x, z);
    if (active == NoSector) return false;
    int ready;
    do {
        ready = readSector(s, active, true, 0, 0);
    } while (!ready);
    return ready > 0 && sectorIndexActivate(&s->index, active);
}

// WorldGfx_CloseRangeChunksInit can request a point away from Harry.
// Use all four IPDs if the requested point lies in a junction. Don't
// treat the temporary move or return to the player as a travel vector.
int sectorStreamFocus(SectorStream *s, int x, int z)
{
    if (!s->file || s->index.active >= s->index.count) return -1;
    s->havePosition = false;
    s->directionX = s->directionZ = 0;
    unsigned next = sectorIndexFind(&s->index,x,z);
    for (unsigned i = 0; i < s->index.count; i++) {
        const WorldSector *sector = &s->index.sectors[i];
        if (junction(sector) && sectorMargin(sector,x,z) >= 0) {
            next = i;
            break;
        }
    }
    if (next == NoSector) return -1;
    if (next == s->index.active) return 0;
    return readSector(s,next,true,0,0);
}

int sectorStreamRead(SectorStream *s, int x, int z)
{
    if (!s->file || s->index.active >= s->index.count) return -1;
    int dx = s->havePosition ? x-s->previousX : 0;
    int dz = s->havePosition ? z-s->previousZ : 0;
    s->previousX = x;
    s->previousZ = z;
    s->havePosition = true;
    // Ignore sub-centimetre collision corrections against walls.
    if (abs(dx) >= 40 || abs(dz) >= 40) {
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
    if (activeMargin < 0) {
        // Scripted warps can land beyond all of the loaded sector's neighbors.
        next = sectorIndexFind(&s->index, x, z);
        if (next != NoSector) margin = sectorMargin(&s->index.sectors[next], x, z);
    }
    int threshold = activeMargin < 2*4096 ? 0 : 4*4096;
    bool canSwitch = next != NoSector && margin > activeMargin+threshold;
    dx = s->directionX;
    dz = s->directionZ;
    // Reserve 12 metres of travel for reads beyond the 16 metre view.
    // Rank the entire approach so a distant block cannot displace the
    // overlapping pair that still covers the player at a junction.
    int size = abs(dx) > abs(dz) ? abs(dx) : abs(dz);
    if (size && size <= 4096 && activeMargin >= 0) {
        canSwitch = false;
        const WorldSector *active = &s->index.sectors[s->index.active];
        if (approachingJunction(active, x, z, dx, dz)) return 0;
        int aheadX = x+dx*(28*4096)/size, aheadZ = z+dz*(28*4096)/size;
        int best = sectorMargin(active, aheadX, aheadZ);
        next = NoSector;
        for (unsigned i = 0; i < s->index.neighborCount; i++) {
            unsigned id = s->index.neighbors[i];
            const WorldSector *candidate = &s->index.sectors[id];
            int here = sectorMargin(candidate, x, z);
            if (approachingJunction(candidate, x, z, dx, dz)) {
                next = id;
                margin = here;
                break;
            }
            if (junction(candidate)) continue;
            // WorldMap_ChunkLoad considers both current and projected
            // chunks. A DSi pair must cover the current position before
            // it can replace collision. A farther pair that only touches
            // the edge cannot take us across it, even if the view fits.
            if (here < 0) continue;
            int there = sectorMargin(candidate, aheadX, aheadZ);
            int score = here < there ? here : there;
            if (score > best || (score == best && next != NoSector && id == s->pending)) {
                next = id;
                best = score;
                margin = here;
            }
        }
        if (next != NoSector) {
            int viewX = x+dx*(16*4096)/size, viewZ = z+dz*(16*4096)/size;
            const WorldSector *candidate = &s->index.sectors[next];
            canSwitch = margin >= 0 && (junction(candidate) ||
                        sectorMargin(candidate, viewX, viewZ) > sectorMargin(active, viewX, viewZ)+4096);
        }
    } else if (!canSwitch || (!size && activeMargin >= 2*4096)) {
        canSwitch = false;
        // Keep the current read across stationary frames.
        next = s->pending;
    }
    if (next == NoSector) return 0;
    return readSector(s,next,canSwitch,size,activeMargin);
}
