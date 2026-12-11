#include <nds.h>
#include <string.h>
#include "vram_layout.h"

static bool textureFits(unsigned offset, const void *texture, size_t textureBytes,
                        unsigned firstPalette, const void *palettes, size_t paletteBytes)
{
    return texture && palettes && textureBytes && paletteBytes && !(offset & 7) &&
           !(paletteBytes % TexturePaletteBytes) && offset <= TextureBankBytes &&
           textureBytes <= TextureBankBytes-offset && firstPalette < TexturePaletteBankBytes/TexturePaletteBytes &&
           paletteBytes/TexturePaletteBytes <= TexturePaletteBankBytes/TexturePaletteBytes-firstPalette;
}

static void upload(void *destination, const void *texture, size_t textureBytes,
                   unsigned firstPalette, const void *palettes, size_t paletteBytes)
{
    vramSetBankE(VRAM_E_LCD);
    memcpy(destination, texture, textureBytes);
    memcpy((uint8_t *)VRAM_E+TexturePaletteBytes*firstPalette, palettes, paletteBytes);
    vramSetBankE(VRAM_E_TEX_PALETTE);
}

bool uploadTextureBankD(unsigned offset, const void *texture, size_t textureBytes,
                        unsigned firstPalette, const void *palettes, size_t paletteBytes)
{
    if (!textureFits(offset, texture, textureBytes, firstPalette, palettes, paletteBytes)) return false;
    vramSetBankD(VRAM_D_LCD);
    upload((uint8_t *)VRAM_D+offset, texture, textureBytes, firstPalette, palettes, paletteBytes);
    vramSetBankD(VRAM_D_TEXTURE_SLOT1);
    return true;
}

bool uploadEnemyTexture(unsigned slot, const void *texture, size_t textureBytes,
                        const void *palettes, size_t paletteBytes, ActorTextureRegion *region)
{
    if (!region || slot >= EnemyTextureSlots || (textureBytes & 7) || textureBytes > EnemyTextureSlotBytes ||
        paletteBytes > EnemyPaletteSlotRows*TexturePaletteBytes) return false;
    unsigned offset = slot*EnemyTextureSlotBytes;
    unsigned firstPalette = EnemyFirstPalette+slot*EnemyPaletteSlotRows;
    if (!textureFits(offset, texture, textureBytes, firstPalette, palettes, paletteBytes)) return false;
    vramSetBankB(VRAM_B_LCD);
    upload((uint8_t *)VRAM_B+offset, texture, textureBytes, firstPalette, palettes, paletteBytes);
    vramSetBankB(VRAM_B_TEXTURE_SLOT2);
    *region = (ActorTextureRegion){EnemyTextureOffset+offset, firstPalette};
    return true;
}
