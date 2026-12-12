#include <assert.h>
#include "room_catalog.h"
#include "sector_index.h"

static bool restored;
bool arenaCleared(void) { return restored; }

static long openStream(SectorStream *stream, RoomId id, int x, int z)
{
    char path[64];
    snprintf(path, sizeof path, "%s.dat", roomAssetName(id));
    FILE *file = fopen(path, "rb");
    assert(file && !fseek(file, 0, SEEK_END));
    long bytes = ftell(file);
    rewind(file);
    return sectorStreamOpen(stream, file, bytes, x, z, roomStorage(id) == RoomStreamed);
}

int main(void)
{
    SectorStream stream = {0};
    assert(!roomDescription(0) && !roomDescription(roomIdLimit));
    assert(roomStorage(MusicRoom) == RoomFlat && roomStorage(SchoolStreet) == RoomStreamed);
    assert(roomKeepsOverlay(SchoolStreet, GordonYard) && !roomKeepsOverlay(SchoolStreet, BalkanChurch));
    assert(roomOverlay(BoilerRoom) == MapSchoolGround);
    restored = true;
    assert(roomOverlay(BoilerRoom) == MapSchoolRestored);
    assert(!strcmp(roomAssetName(BoilerRoom), "restoredboiler"));
    const int entries[][3] = {
        {GordonHouse, 115, 298}, {BridgeControl, -45, 346}, {BalkanChurch, 18, 14}, {GordonYard, 56, 382}
    };
    for (unsigned i = 0; i < sizeof entries/sizeof entries[0]; i++) {
        assert(openStream(&stream, entries[i][0], entries[i][1]*4096, entries[i][2]*4096) > 0);
        assert(stream.index.count == 1 && stream.index.active == 0);
        sectorStreamClose(&stream);
    }
    assert(openStream(&stream, SchoolStreet, 0, 0) < 0);
    sectorStreamClose(&stream);
    assert(openStream(&stream, SchoolStreet, 194*4096, -94*4096) > 0);
    assert(stream.index.active != 0);
    unsigned peak = 0;
    for (unsigned i = 0; i < stream.index.count; i++) {
        const WorldSector *target = &stream.index.sectors[i];
        int x = (target->minX+target->maxX)/2, z = (target->minZ+target->maxZ)/2;
        unsigned active = stream.index.active;
        for (unsigned step = 0; ; step++) {
            assert(step < 64);
            int ready = sectorStreamRead(&stream, x, z);
            assert(ready >= 0 && stream.index.active == active && stream.read <= (step+1)*8192);
            if (ready) break;
        }
        assert(stream.pending == i && stream.read == target->size);
        if (stream.read > peak) peak = stream.read;
        assert(!fseek(stream.file, target->offset, SEEK_SET));
        for (unsigned j = 0; j < stream.read; j++) assert(fgetc(stream.file) == stream.buffer[j]);
        sectorIndexActivate(&stream.index, i);
    }
    printf("Verified %u sector reads, peak %u bytes, four indexed rooms and restored overlay.\n",
           stream.index.count, peak);
    sectorStreamClose(&stream);
    assert(!stream.file && !stream.buffer && !stream.index.sectors);
}
