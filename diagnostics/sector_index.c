// Synthetic index with more sectors than the former fixed-size table.
#include "sector_index.h"
#include <assert.h>
#include <string.h>

enum { Count = 30, Span = 40*4096 };
int main(int argc, char **argv)
{
    assert(argc <= 2);
    FILE *file = argc == 2 ? fopen(argv[1], "rb") : tmpfile();
    assert(file);
    if (argc == 1) {
        struct { char magic[4]; uint32_t count; } header = {{'S','H','S','T'}, Count};
        assert(fwrite(&header, sizeof header, 1, file) == 1);
        WorldSector sector[Count];
        for (unsigned i = 0; i < Count; i++) {
            int x = ((int)i-15)*Span;
            sector[i] = (WorldSector){x, 0, x+2*Span, Span,
                                     sizeof header+sizeof sector+i, 1};
        }
        assert(fwrite(sector, sizeof sector[0], Count, file) == Count);
        for (unsigned i = 0; i < Count; i++) assert(fputc(i, file) != EOF);
    }
    assert(fseek(file, 0, SEEK_END) == 0);
    long bytes = ftell(file);
    rewind(file);
    SectorIndex index = {0};
    assert(sectorIndexLoad(&index, file, bytes));
    if (argc == 1) {
        assert(index.count == Count);
        assert(sectorIndexFind(&index, 15*Span+Span/2, Span/2) == 29);
        assert(sectorIndexFind(&index, -16*Span, 0) == NoSector);
        int margin;
        sectorIndexActivate(&index, 15);
        assert(index.neighborCount == 4);
        assert(sectorIndexNeighbor(&index, Span/3, Span/2, &margin) == 14 && margin > 0);
        assert(sectorIndexNeighbor(&index, 4*Span+1, Span/2, &margin) == NoSector);
        assert(sectorIndexNeighbor(&index, 3*Span/2, Span/2, &margin) == 16 && margin > 0);

        rewind(file);
        assert(!sectorIndexLoad(&index, file, bytes-1));
        assert(!index.sectors && !index.neighbors);
    } else {
        for (unsigned i = 0; i < index.count; i++) {
            sectorIndexActivate(&index, i);
            assert(index.neighborCount || index.count == 1);
        }
    }
    sectorIndexRelease(&index);
    assert(fclose(file) == 0);
    puts("Verified sector bounds, adjacency and index capacity.");
}
