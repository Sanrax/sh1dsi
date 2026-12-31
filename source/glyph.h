#ifndef SH1_GLYPH_H
#define SH1_GLYPH_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint8_t x, y, ink, instant, mask[14][11];
} Glyph;

bool glyphsRead(FILE *file, Glyph *data, unsigned count);
uint16_t glyphColor(uint16_t white, unsigned ink);
unsigned glyphsVisible(const Glyph *text, unsigned count, unsigned elapsed);
void glyphsDraw(uint16_t *pixels, const Glyph *text, unsigned count);

#endif
