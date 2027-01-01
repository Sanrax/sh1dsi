#include <nds.h>
#include <string.h>
#include "vram_layout.h"

static bool textureFits(unsigned offset, const void *texture, size_t textureBytes,
                        unsigned firstPalette, const void *palettes, size_t paletteBytes)
{
    return texture && palettes && textureBytes && paletteBytes && !(offset & 7) &&
           !(paletteBytes % TexturePaletteBytes) && offset <= TextureBankBytes &&
           textureBytes <= TextureBankBytes-offset && firstPalette < EffectFirstPalette &&
           paletteBytes/TexturePaletteBytes <= EffectFirstPalette-firstPalette;
}

static void upload(void *destination, const void *texture, size_t textureBytes,
                   unsigned firstPalette, const void *palettes, size_t paletteBytes)
{
    vramSetBankE(VRAM_E_LCD);
    memcpy(destination, texture, textureBytes);
    memcpy((uint8_t *)VRAM_E+TexturePaletteBytes*firstPalette, palettes, paletteBytes);
    vramSetBankE(VRAM_E_TEX_PALETTE);
}

// Use the end of C above Harry and the silver medallion. D stays available to the street.
bool uploadFieldTile(unsigned slot, const void *tile, const void *palette)
{
    if (!tile || !palette || slot >= FieldTiles) return false;
    vramSetBankC(VRAM_C_LCD);
    upload((uint8_t *)VRAM_C+FieldItemOffset+slot*FieldTileBytes, tile, FieldTileBytes,
           ActorFirstPalette+slot, palette, TexturePaletteBytes);
    vramSetBankC(VRAM_C_TEXTURE_SLOT0);
    return true;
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

// The four BLD tiles fit in the unused end of a model slot. Full-size
// models retain the entire slot. Restore the tiles on the next small upload.
static uint32_t blood[BloodTextureBytes/4];
static unsigned poolOffset;
static bool bloodReady;

bool loadBloodTexture(FILE *file)
{
    poolOffset = 0;
    bloodReady = fread(blood, sizeof blood, 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
    return bloodReady;
}

unsigned bloodTextureOffset(void) { return poolOffset; }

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
    unsigned tail = offset+EnemyTextureSlotBytes-BloodTextureBytes;
    if (textureBytes > EnemyTextureSlotBytes-BloodTextureBytes) {
        if (poolOffset == EnemyTextureOffset+tail) poolOffset = 0;
    } else if (bloodReady && (!poolOffset || EnemyTextureOffset+tail < poolOffset)) {
        memcpy((uint8_t *)VRAM_B+tail, blood, sizeof blood);
        poolOffset = EnemyTextureOffset+tail;
    }
    vramSetBankB(VRAM_B_TEXTURE_SLOT2);
    *region = (ActorTextureRegion){EnemyTextureOffset+offset, firstPalette};
    return true;
}

bool uploadEffectTexture(FILE *file)
{
    char magic[4];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHFX", 4)) return false;
    // FAT can issue byte writes. Use the same halfword-safe staging as room uploads.
    uint32_t block[512];
    vramSetBankB(VRAM_B_LCD);
    unsigned done = 0;
    while (done < EffectTextureBytes && fread(block, sizeof block, 1, file) == 1) {
        // The first 32 transparent A3I5 texels can also be sampled as
        // an 8x8 RGB16 ordered dither. Both 0x10 and 0x02 have zero alpha.
        if (!done) {
            for (unsigned row = 0; row < 8; row++) {
                if (block[row]) {
                    vramSetBankB(VRAM_B_TEXTURE_SLOT2);
                    return false;
                }
                block[row] = row & 1 ? 0x02100210 : 0x10021002;
            }
        }
        memcpy((uint8_t *)VRAM_B+EffectTextureOffset+done, block, sizeof block);
        done += sizeof block;
    }
    vramSetBankB(VRAM_B_TEXTURE_SLOT2);
    if (done != EffectTextureBytes || fgetc(file) != EOF || ferror(file)) return false;
    vramSetBankE(VRAM_E_LCD);
    // Effects modulate index zero. The dither uses indices one and two.
    volatile uint16_t *palette = (volatile uint16_t *)VRAM_E + EffectFirstPalette*16;
    palette[0] = 0x7fff;
    palette[1] = 0;
    palette[2] = RGB15(16,16,16);
    vramSetBankE(VRAM_E_TEX_PALETTE);
    return true;
}
