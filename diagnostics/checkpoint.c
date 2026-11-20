// SPDX-License-Identifier: GPL-3.0-only
// Run in an empty temporary working directory. This fixture uses synthetic poses.
#include "checkpoint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void truncateCopy(const char *name, size_t keep)
{
    unsigned char bytes[32];
    FILE *f = fopen(name, "rb");
    assert(f && fread(bytes, 1, keep, f) == keep);
    assert(fclose(f) == 0);
    f = fopen(name, "wb");
    assert(f && fwrite(bytes, 1, keep, f) == keep);
    assert(fclose(f) == 0);
}

int main(void)
{
    Checkpoint first = { .x = 250000, .z = 576000, .yaw = 1024, .room = 9,
                         .flags = PianoSolved | SilverHeld | LatchOpen | NotebookRead,
                         .saves = 1, .ticks = 3600 };
    Checkpoint second = first, loaded;
    second.saves++;
    second.ticks += 600;
    second.flags |= DrinkHeld | KitHeld | ChemicalTaken;

    for (unsigned i = 0; i < SaveSlots; i++) {
        assert(checkpointRead(".", i, &loaded) == SlotEmpty);
        assert(checkpointWrite(".", i, &first));
        assert(checkpointRead(".", i, &loaded) == SlotReady);
        assert(memcmp(&loaded, &first, sizeof loaded) == 0);
    }
    assert(!checkpointWrite(".", SaveSlots, &first));
    assert(checkpointRead(".", SaveSlots, &loaded) == SlotUnavailable);

    for (size_t length = 0; length < 32; length++) {
        assert(checkpointWrite(".", 0, &second));
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(memcmp(&loaded, &second, sizeof loaded) == 0);
        truncateCopy("note01b.sav", length);
        assert(checkpointRead(".", 0, &loaded) == SlotReady);
        assert(memcmp(&loaded, &first, sizeof loaded) == 0);
    }
    truncateCopy("note01a.sav", 3);
    assert(checkpointRead(".", 0, &loaded) == SlotDamaged);
    assert(checkpointWrite(".", 0, &second));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    assert(memcmp(&loaded, &second, sizeof loaded) == 0);

    second.flags |= 128;
    assert(!checkpointWrite(".", 0, &second));
    second.flags = SilverHeld;
    assert(!checkpointWrite(".", 0, &second));
    assert(checkpointRead(".", 0, &loaded) == SlotReady);
    puts("Verified 11 slots, interrupted writes, repair and flag validation.");
    return 0;
}
