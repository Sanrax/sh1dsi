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

bool uploadEnemyTexture(unsigned slot, const void *texture, size_t textureBytes,
                        const void *palettes, size_t paletteBytes, ActorTextureRegion *region)
{
    if (!region || slot >= EnemyTextureSlots || (textureBytes & 7) || textureBytes > EnemyTextureSlotBytes ||
        paletteBytes > EnemyPaletteSlotRows*TexturePaletteBytes) return false;
    ActorTextureRegion location = {slot*EnemyTextureSlotBytes, ActorFirstPalette+slot*EnemyPaletteSlotRows};
    if (!uploadTextureBankD(location.offset, texture, textureBytes,
                            location.firstPalette, palettes, paletteBytes)) return false;
    *region = location;
    return true;
}
