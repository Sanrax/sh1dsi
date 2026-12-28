#include "overlay_table.h"
#include <string.h>

_Static_assert(sizeof(OverlayBlock) == 8, "overlay directory layout");

bool overlayTablesRead(FILE *file, const char magic[4], unsigned version,
                       unsigned firstBytes, unsigned secondBytes,
                       MapOverlay layout, MapOverlay active, OverlayTables *tables)
{
    struct { char magic[4]; uint16_t version, maps; OverlayBlock block[MapOverlayCount]; } index;
    if ((unsigned)layout >= MapOverlayCount || (unsigned)active >= MapOverlayCount ||
        fread(&index, sizeof index, 1, file) != 1 || memcmp(index.magic, magic, 4) ||
        index.version != version || index.maps != MapOverlayCount) return false;
    unsigned end = sizeof index;
    for (unsigned i = 0; i < MapOverlayCount; i++) {
        const OverlayBlock *b = &index.block[i];
        if (!b->offset && !b->first && !b->second) continue;
        if (b->offset != end) return false;
        end += b->first*firstBytes + b->second*secondBytes;
    }
    if (fseek(file, 0, SEEK_END) || ftell(file) != (long)end) return false;
    tables->layout = index.block[layout];
    tables->active = index.block[active];
    return tables->layout.offset && tables->active.offset;
}
