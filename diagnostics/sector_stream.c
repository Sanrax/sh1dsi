#include <assert.h>
#include <stdlib.h>
#include <math.h>
#include "room_catalog.h"
#include "sector_index.h"
#include "collision.h"

// Link with collision.c, sector_index.c and room_catalog.c, with section GC.
static RoomId loadedRoom;
static RoomOrigin loadedOrigin;
unsigned roomDoorCount;
RoomId roomCurrent(void) { return loadedRoom; }
RoomOrigin roomOrigin(void) { return loadedOrigin; }
const Door *roomDoor(unsigned i) { (void)i; assert(0); return NULL; }
unsigned sqrt32(unsigned value) { return (unsigned)sqrt(value); }
unsigned lockerFlags(void) { return 0; }
bool shotgunStallOpened(void) { return false; }
bool boilerGateOpened(void) { return false; }
bool drawbridgeLowered(void) { return false; }

static void checkCollision(const SectorStream *s)
{
    struct {
        char magic[4];
        uint16_t pages, batches;
        uint32_t textures, palettes;
        uint8_t id, flags;
        uint16_t split;
        int32_t x,z;
    } h;
    assert(sizeof h == 28 && s->read > sizeof h);
    memcpy(&h, s->buffer, sizeof h);
    assert(h.id==loadedRoom && (!memcmp(h.magic,"SHME",4) || !memcmp(h.magic,"SHMF",4)));
    loadedOrigin = (RoomOrigin){16*h.x,16*h.z};
    unsigned offset = sizeof h + h.pages*12 + h.textures + h.palettes;
    assert(offset < s->read);
    RoomInput input = {.next = s->buffer+offset, .end = s->buffer+s->read};
    EdgeLayout layout = memcmp(h.magic,"SHMF",4) ? HeightEdges : HeightEdgesAndCylinders;
    if (!collisionLoad(&input, h.id, layout, NoFloorData, loadedOrigin)) {
        fprintf(stderr, "Room %u sector %u rejected its collision data.\n", h.id, s->pending);
        assert(0);
    }
}

static bool restored;
bool arenaCleared(void) { return restored; }

static long openStream(SectorStream *stream, RoomId id, int x, int z)
{
    loadedRoom = id;
    char path[64];
    snprintf(path, sizeof path, "%s.dat", roomAssetName(id));
    FILE *file = fopen(path, "rb");
    assert(file && !fseek(file, 0, SEEK_END));
    long bytes = ftell(file);
    rewind(file);
    return sectorStreamOpen(stream, file, bytes, x, z, roomStorage(id) == RoomStreamed);
}

static void checkSectors(SectorStream *input, const char *name)
{
    unsigned peak = 0;
    unsigned first = (input->index.active+1)%input->index.count;
    for (unsigned n = 0; n < input->index.count; n++) {
        unsigned i = (first+n)%input->index.count;
        const WorldSector *target = &input->index.sectors[i];
        int x = (target->minX+target->maxX)/2, z = (target->minZ+target->maxZ)/2;
        unsigned active = input->index.active;
        for (unsigned step = 0; ; step++) {
            assert(step < 64);
            int ready = sectorStreamRead(input, x, z);
            assert(ready >= 0 && input->index.active == active && input->read <= (step+1)*8192);
            if (ready) break;
        }
        assert(input->pending == i && input->read == target->size);
        checkCollision(input);
        if (input->read > peak) peak = input->read;
        assert(!fseek(input->file, target->offset, SEEK_SET));
        for (unsigned j = 0; j < input->read; j++) assert(fgetc(input->file) == input->buffer[j]);
        sectorIndexActivate(&input->index, i);
    }
    printf("Verified %u %s sectors, peak %u bytes.\n", input->index.count, name, peak);
    sectorStreamClose(input);
    assert(!input->file && !input->buffer && !input->index.sectors);
}

// Run south from OPEN.DMS and turn west toward the alley. Interleave
// stationary frames and small sliding corrections at both junctions.
static void checkApproach(SectorStream *s, int x, int z, int dx, int dz, int steps, unsigned sector)
{
    unsigned starts = 0, switches = 0;
    for (int i = 0; i < steps; ++i) {
        unsigned previous = s->pending;
        x += dx;
        z += dz;
        int ready = sectorStreamRead(s, x, z);
        assert(ready >= 0);
        if (previous != s->pending) ++starts;
        if (ready) {
            assert(s->pending == sector);
            assert(sectorMargin(&s->index.sectors[sector], x, z) >= 0);
            assert(sectorMargin(&s->index.sectors[s->index.active], x+dx*112, z+dz*112) >= 0);
            sectorIndexActivate(&s->index, sector);
            ++switches;
        }
        if (i%9 == 0) {
            assert(!sectorStreamRead(s, x+3, z-2));
            assert(!sectorStreamRead(s, x, z));
        }
    }
    assert(starts == 1 && switches == 1 && s->index.active == sector);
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
        {Cafe, 2, 271}, {AlleyAmbush, -251, 218},
        {NightmareAlley, -270, 255}, {AlleyDeadEnd, -190, 225},
        {AlleyEntrance, -96, 247}, {GordonHouse, 115, 298}, {BridgeControl, -45, 346}, {BalkanChurch, 18, 14}, {GordonYard, 56, 382}
    };
    for (unsigned i = 0; i < sizeof entries/sizeof entries[0]; i++) {
        assert(openStream(&stream, entries[i][0], entries[i][1]*4096, entries[i][2]*4096) > 0);
        assert(stream.index.count == 1 && stream.index.active == 0);
        stream.read=stream.index.sectors[0].size;
        stream.buffer=malloc(stream.read);
        assert(stream.buffer && fread(stream.buffer,stream.read,1,stream.file)==1);
        checkCollision(&stream);
        if (loadedRoom == Cafe) {
            // The flush mat sits between the aisle and point 6.
            int x=3*4096, z=1103872;
            for (int step=0; step<120; step++)
                collisionMove(&x,&z,-96,0,collisionFloor(x,z).height);
            assert(x>=3276 && x<=3276+2048 && abs(z-1103872)<2048);
            puts("Verified Cafe door reach across the mat.");
        }
        if (loadedRoom == NightmareAlley || loadedRoom == AlleyAmbush) {
            CombatPoint from = {-259*4096, -4096, 239*4096}, to = from;
            to.z = 243*4096;
            assert(collisionBlocksLine(from,to) == (loadedRoom == AlleyAmbush));
        }
        sectorStreamClose(&stream);
    }
    assert(openStream(&stream, SchoolStreet, 0, 0) < 0);
    sectorStreamClose(&stream);
    assert(openStream(&stream, SchoolStreet, 194*4096, -94*4096) > 0);
    assert(stream.index.active != 0);
    checkSectors(&stream, "school street");
    assert(openStream(&stream, OpeningStreet, -25395, 657408) > 0);
    assert(stream.index.active == 0 && roomOverlay(OpeningStreet) == Map0S00);
    checkSectors(&stream, "opening");
    assert(openStream(&stream, OpeningStreet, -6*4096, 153*4096) > 0);
    assert(!sectorStreamRead(&stream, -6*4096, 153*4096));
    checkApproach(&stream, -6*4096, 153*4096, 0, -512, 25*8, 7);
    checkApproach(&stream, -6*4096, 128*4096, -512, 0, 52*8, 1);
    sectorStreamClose(&stream);
}
