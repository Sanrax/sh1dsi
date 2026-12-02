#ifndef SH1_VRAM_LAYOUT_H
#define SH1_VRAM_LAYOUT_H

#include <stdbool.h>
#include <stddef.h>

// C and D map to contiguous texture addresses. E holds 16-color CLUT rows.
enum {
    TextureBankBytes = 128*1024, TexturePaletteBankBytes = 64*1024,
    TexturePaletteBytes = 32, HarryFirstPalette = 64, HarryPaletteRows = 15,
    ActorFirstPalette = HarryFirstPalette + HarryPaletteRows,
    ChurchActorPaletteRows = 11, ChurchFirstItemPalette = ActorFirstPalette + ChurchActorPaletteRows,
    ChurchItemOffset = 108*1024, ChurchItemTileBytes = 2048, ChurchSkinOffset = 112*1024,
    SharedActorTextureOffset = 0
};

_Static_assert(ChurchItemOffset+2*ChurchItemTileBytes == ChurchSkinOffset, "church texture layout");

bool uploadTextureBankD(unsigned offset, const void *texture, size_t textureBytes,
                        unsigned firstPalette, const void *palettes, size_t paletteBytes);

#endif
