#include "glyph.h"

bool glyphsRead(FILE *file, Glyph *data, unsigned count)
{
    if (fread(data, sizeof *data, count, file) != count) return false;
    for (unsigned i = 0; i < count; i++) {
        const Glyph *g = &data[i];
        if (g->x > 256-11 || g->y > 192-14 || g->ink > 3 || g->instant > (i == 0)) return false;
        for (unsigned y = 0; y < 14; y++)
            for (unsigned x = 0; x < 11; x++)
                if (g->mask[y][x] > 15) return false;
    }
    return true;
}

// USA Gfx_MapMsg_Draw advances two printed glyphs per update. The
// opening replay shows length 0, 2, 4 at VBlanks 3000, 3002, 3004.
// Gfx_MapMsg_StringDraw consumes no length for spaces or line breaks.
unsigned glyphsVisible(const Glyph *text, unsigned count, unsigned elapsed)
{
    unsigned length = elapsed & ~1u;
    return !count || text->instant || length >= count ? count : length;
}

void glyphsDraw(uint16_t *pixels, const Glyph *text, unsigned count)
{
    for (unsigned i = 0; i < count; i++) {
        const Glyph *g = &text[i];
        for (unsigned y = 0; y < 14; y++) {
            uint16_t *row = pixels+(g->y+y)*128;
            for (unsigned x = 0; x < 11; x++) {
                unsigned ink = g->mask[y][x];
                if (!ink) continue;
                // Bitmap VRAM accepts halfword stores. Preserve the adjacent
                // pixel when glyphs share a halfword at their bearings.
                unsigned col = g->x+x, shift = (col & 1)*8;
                row[col/2] = (row[col/2] & ~(255u << shift)) | ((ink+16*g->ink) << shift);
            }
        }
    }
}
