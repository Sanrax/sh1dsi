#include <nds.h>
#include <string.h>
#include "vram_layout.h"

bool uploadTextureBankD(unsigned offset, const void *texture, size_t textureBytes,
                        unsigned firstPalette, const void *palettes, size_t paletteBytes)
{
    if (!texture || !palettes || !textureBytes || !paletteBytes || (offset & 7) ||
        (paletteBytes % TexturePaletteBytes) || offset > TextureBankBytes ||
        textureBytes > TextureBankBytes-offset || firstPalette >= TexturePaletteBankBytes/TexturePaletteBytes ||
        paletteBytes/TexturePaletteBytes > TexturePaletteBankBytes/TexturePaletteBytes-firstPalette)
        return false;
    vramSetBankD(VRAM_D_LCD);
    vramSetBankE(VRAM_E_LCD);
    memcpy((uint8_t *)VRAM_D+offset, texture, textureBytes);
    memcpy((uint8_t *)VRAM_E+TexturePaletteBytes*firstPalette, palettes, paletteBytes);
    vramSetBankD(VRAM_D_TEXTURE_SLOT1);
    vramSetBankE(VRAM_E_TEX_PALETTE);
    return true;
}
