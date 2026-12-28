#ifndef SH1_OVERLAY_TABLE_H
#define SH1_OVERLAY_TABLE_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "map_overlay.h"

typedef struct {
    uint32_t offset;
    uint16_t first, second;
} OverlayBlock;

// Restored rooms can keep their original layout while changing scripts.
typedef struct {
    OverlayBlock layout, active;
} OverlayTables;

bool overlayTablesRead(FILE *file, const char magic[4], unsigned version,
                       unsigned firstBytes, unsigned secondBytes,
                       MapOverlay layout, MapOverlay active, OverlayTables *tables);
#endif
