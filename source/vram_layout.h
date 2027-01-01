#ifndef SH1_VRAM_LAYOUT_H
#define SH1_VRAM_LAYOUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// C, D and B map to texture slots 0, 1 and 2. E holds 16-color CLUT rows.
enum {
    TextureBankBytes = 128*1024, TexturePaletteBankBytes = 64*1024,
    HarryTextureOffset = 80*1024, HarryTextureBytes = 256*256/2,
    TexturePaletteBytes = 32, HarryFirstPalette = 96, HarryPaletteRows = 26,
    ActorFirstPalette = HarryFirstPalette + HarryPaletteRows,
    ChurchActorPaletteRows = 11, ChurchFirstItemPalette = ActorFirstPalette + ChurchActorPaletteRows,
    ChurchItemOffset = 108*1024, ChurchItemTileBytes = 2048, ChurchItemCount = 2, ChurchSkinOffset = 112*1024,
    FieldTileBytes = 2048, FieldTiles = 4, FieldItemOffset = TextureBankBytes-FieldTiles*FieldTileBytes,
    SharedActorTextureOffset = 0,
    EnemyTextureOffset = 2*TextureBankBytes, EnemyFirstPalette = ChurchFirstItemPalette+ChurchItemCount,
    EnemyTextureSlots = 3, EnemyTextureSlotBytes = 32*1024, EnemyPaletteSlotRows = 16,
    BloodTextureBytes = 32*128,
    EffectTextureOffset = EnemyTextureSlots*EnemyTextureSlotBytes, EffectTextureBytes = 128*256,
    EffectFirstPalette = EnemyFirstPalette+EnemyTextureSlots*EnemyPaletteSlotRows
};

_Static_assert(ChurchItemOffset+ChurchItemCount*ChurchItemTileBytes == ChurchSkinOffset, "church texture layout");
_Static_assert(HarryTextureOffset+HarryTextureBytes <= FieldItemOffset, "player texture layout");
_Static_assert(EffectTextureOffset+EffectTextureBytes <= TextureBankBytes, "enemy texture layout");
_Static_assert((EffectFirstPalette+2)*TexturePaletteBytes <=
               TexturePaletteBankBytes, "enemy palette layout");

typedef struct { unsigned offset, firstPalette; } ActorTextureRegion;

bool uploadFieldTile(unsigned slot, const void *tile, const void *palette);
bool uploadEffectTexture(FILE *file);
bool loadBloodTexture(FILE *file);
unsigned bloodTextureOffset(void);
bool uploadTextureBankD(unsigned offset, const void *texture, size_t textureBytes,
                        unsigned firstPalette, const void *palettes, size_t paletteBytes);
bool uploadEnemyTexture(unsigned slot, const void *texture, size_t textureBytes,
                        const void *palettes, size_t paletteBytes, ActorTextureRegion *region);

#endif
