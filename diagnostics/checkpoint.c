// SPDX-License-Identifier: GPL-3.0-only
// Run in an empty temporary working directory. This fixture uses synthetic poses.
#include "checkpoint.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static void truncateCopy(const char *name, size_t keep)
{
    unsigned char *bytes = malloc(keep ? keep : 1);
    assert(bytes);
    FILE *f = fopen(name, "rb");
    assert(f && fread(bytes, 1, keep, f) == keep);
    assert(fclose(f) == 0);
    f = fopen(name, "wb");
    assert(f && fwrite(bytes, 1, keep, f) == keep);
    assert(fclose(f) == 0);
    free(bytes);
}

static size_t copySize(const char *name)
{
    FILE *file = fopen(name, "rb");
    assert(file && fseek(file, 0, SEEK_END) == 0);
    long size = ftell(file);
    assert(size > 0 && fclose(file) == 0);
    return (size_t)size;
}

static void writeLegacy(const Checkpoint *point)
{
    struct {
        char magic[4];
        uint32_t generation;
        int32_t x, z;
        uint32_t ticks, saves;
        uint16_t yaw;
        uint8_t room, flags;
        uint32_t checksum;
    } record = {{'S','H','C','1'}, 1, point->x, point->z, point->ticks, point->saves,
                point->yaw, point->room, point->flags, 2166136261u};
    assert(sizeof record == 32);
    const unsigned char *bytes = (const unsigned char *)&record;
    for (unsigned i = 0; i < 28; i++) record.checksum = (record.checksum ^ bytes[i]) * 16777619u;
    FILE *file = fopen("note01a.sav", "wb");
    assert(file && fwrite(&record, sizeof record, 1, file) == 1 && fclose(file) == 0);
}

static bool same(const Checkpoint *a, const Checkpoint *b)
{
    return a->x == b->x && a->z == b->z && a->yaw == b->yaw && a->room == b->room &&
           a->flags == b->flags && a->saves == b->saves && a->ticks == b->ticks;
}

int main(void)
{
    Checkpoint first = { .x = 250000, .z = 576000, .yaw = 1024, .room = 9,
                         .flags = PianoSolved | SilverHeld | LatchOpen | NotebookRead,
                         .saves = 1, .ticks = 3600 };
    Checkpoint second = first, loaded;
    second.saves++;
    second.ticks += 600;
    second.flags |= DrinkHeld | KitHeld | ChemicalTaken | HandOpened | GoldHeld | TowerFlags;

    for (unsigned i = 0; i < SaveSlots; i++) {
        assert(checkpointRead(".", i, &loaded) == SlotEmpty);
        if (!i) writeLegacy(&first);
        else assert(checkpointWrite(".", i, &first));
        assert(checkpointRead(".", i, &loaded) == SlotReady);
        assert(same(&loaded, &first));
    }
    assert(!checkpointWrite(".", SaveSlots, &first));
    assert(checkpointRead(".", SaveSlots, &loaded) == SlotUnavailable);

    size_t recordSize = copySize("note02a.sav");
    for (size_t length = 0; length < recordSize; length++) {
        assert(checkpointWrite(".", 0, &second));
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(same(&loaded, &second));
        truncateCopy("note01b.sav", length);
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(same(&loaded, &first));
    }
    truncateCopy("note01a.sav", 3);
    assert(checkpointRead(".", 0, &loaded) == SlotDamaged);
    assert(checkpointWrite(".", 0, &second));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    assert(same(&loaded, &second));

    second.flags = MoonPlaced;
    assert(!checkpointWrite(".", 0, &second));
    second.flags = SunPlaced | ChemicalTaken | HandOpened;
    assert(!checkpointWrite(".", 0, &second));
    second.flags = GoldHeld | ChemicalTaken;
    assert(!checkpointWrite(".", 0, &second));
    second.flags = HandOpened;
    assert(!checkpointWrite(".", 0, &second));
    second.flags = SilverHeld;
    assert(!checkpointWrite(".", 0, &second));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    printf("Verified 11 slots, every truncation through %zu bytes, repair and flag validation.\n", recordSize);
    return 0;
}
