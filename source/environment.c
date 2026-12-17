// SPDX-License-Identifier: GPL-3.0-only
// WorldEnv_MapPresetSet and WorldEnvRender_FogDistanceSet, USA 1.1.
// Copyright (C) 2026 shdecompilations
#include "environment.h"

enum { PresetCount = 21 };
static EnvironmentPreset presets[PresetCount];
static RoomEnvironment maps[MapOverlayCount];
static uint8_t curve[17];

_Static_assert(sizeof(EnvironmentPreset) == 32 && sizeof(RoomEnvironment) == 5, "environment layout");

const RoomEnvironment *environmentForMap(MapOverlay map)
{
    return (unsigned)map < MapOverlayCount && maps[map].overlay == map ? &maps[map] : NULL;
}

const EnvironmentPreset *environmentPreset(unsigned id)
{
    return id < PresetCount && presets[id].distance ? &presets[id] : NULL;
}

bool environmentLoad(FILE *file)
{
    struct { char magic[4]; uint16_t maps, count; uint8_t curve[17], reserved[3]; } header;
    if (fread(&header, sizeof header, 1, file) != 1 || memcmp(header.magic, "SHWE", 4) ||
        !header.maps || header.maps > MapOverlayCount || !header.count || header.count > PresetCount ||
        header.curve[0] || header.curve[16] != 255) return false;
    for (unsigned i = 1; i < 17; i++)
        if (header.curve[i] < header.curve[i-1]) return false;
    memcpy(curve, header.curve, sizeof curve);
    memset(maps, 0xff, sizeof maps);
    memset(presets, 0, sizeof presets);
    for (unsigned i = 0; i < header.maps; i++) {
        RoomEnvironment row;
        if (fread(&row, sizeof row, 1, file) != 1 || row.overlay >= MapOverlayCount ||
            row.flags > 7 || row.weather > 2 || environmentForMap(row.overlay)) return false;
        maps[row.overlay] = row;
    }
    for (unsigned i = 0; i < header.count; i++) {
        EnvironmentPreset row;
        if (fread(&row, sizeof row, 1, file) != 1 || row.id >= PresetCount ||
            environmentPreset(row.id) || row.light > LightDirectional || row.fog > 1 ||
            row.distance < 4096 || row.distance > 128*4096 || !row.limit ||
            row.ambient < 0 || row.ambient > 8192 || row.spot < 0 || row.spot > 8192) return false;
        for (unsigned j = 0; j < 3; j++)
            if (row.tint[j] < 0 || row.tint[j] > 8192) return false;
        presets[row.id] = row;
    }
    for (unsigned i = 0; i < MapOverlayCount; i++) {
        if (!environmentForMap(i)) continue;
        if (!environmentPreset(maps[i].presets.off) || !environmentPreset(maps[i].presets.on)) return false;
    }
    return environmentPreset(4) && environmentPreset(PresetAlleyDark) && environmentPreset(PresetLighter) &&
           environmentPreset(PresetFlash) && environmentPreset(PresetBoilerReturn) &&
           fgetc(file) == EOF && !ferror(file);
}

unsigned environmentFogDensity(unsigned distanceQ8, unsigned depthQ8)
{
    if (depthQ8 >= distanceQ8) return 127;
    unsigned position = (depthQ8 << 12) / distanceQ8;
    unsigned index = position >> 8, fraction = position & 255;
    return ((256-fraction)*curve[index]+fraction*curve[index+1]) >> 9;
}
