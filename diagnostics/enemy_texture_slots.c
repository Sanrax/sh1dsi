// Check the partition using independent synthetic texture and palette data.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <nds.h>
#include "vram_layout.h"

uint8_t testVramB[TextureBankBytes], testVramD[TextureBankBytes], testVramE[TexturePaletteBankBytes];

int main(void)
{
    uint8_t texture[EnemyTextureSlotBytes], palette[EnemyPaletteSlotRows*TexturePaletteBytes];
    ActorTextureRegion regions[EnemyTextureSlots];
    memset(testVramD, 0xa9, sizeof testVramD);
    for (unsigned slot = 0; slot < EnemyTextureSlots; slot++) {
        memset(texture, 0x27+slot, sizeof texture);
        memset(palette, 0x57+slot, sizeof palette);
        assert(uploadEnemyTexture(slot, texture, sizeof texture, palette, sizeof palette, &regions[slot]));
    }
    ActorTextureRegion rejected = {0};
    assert(!uploadEnemyTexture(EnemyTextureSlots, texture, sizeof texture, palette, sizeof palette, &rejected));
    assert(!uploadEnemyTexture(0, texture, sizeof texture+8, palette, sizeof palette, &rejected));
    assert(!uploadEnemyTexture(0, texture, sizeof texture, palette, sizeof palette+32, &rejected));
    assert(!uploadEnemyTexture(0, texture, sizeof texture-1, palette, sizeof palette, &rejected));
    assert(!uploadEnemyTexture(0, texture, sizeof texture, palette, sizeof palette, NULL));
    for (unsigned slot = 0; slot < EnemyTextureSlots; slot++) {
        ActorTextureRegion region = regions[slot];
        assert(region.offset == EnemyTextureOffset+slot*EnemyTextureSlotBytes);
        assert(region.firstPalette == EnemyFirstPalette+slot*EnemyPaletteSlotRows);
        for (unsigned i = 0; i < sizeof texture; i++)
            assert(testVramB[region.offset-EnemyTextureOffset+i] == 0x27+slot);
        for (unsigned i = 0; i < sizeof palette; i++)
            assert(testVramE[region.firstPalette*TexturePaletteBytes+i] == 0x57+slot);
    }
    for (unsigned i = 0; i < sizeof testVramD; i++) assert(testVramD[i] == 0xa9);
    puts("Verified three independent texture and palette slots and invalid upload rejection.");
    return 0;
}
