#ifndef SH1_ROOM_CATALOG_H
#define SH1_ROOM_CATALOG_H

#include "environment.h"
#include "particles.h"
#include "field_audio.h"
#include "vram_layout.h"

typedef struct {
    const char *asset;
    MapOverlay overlay, restoredOverlay;
    const char *restoredAsset;
    const char *enemyAssets[EnemyTextureSlots];
    const char *format; // SHM2 by default for non-sector rooms.
    RoomStorage storage;
    FieldBank audio;
    RoomId sharedLayout;
    bool afterSplitHead;
    uint16_t features;
    RoomId sceneFrom;
    RoomEntryScene entryScene;
    EnvironmentPair environment; // Optional explicit world-object preset pair.
    EnvironmentPair restoredEnvironment;
    int16_t lightOrigin[3]; // Room-local Q8, for a fixed source.
    SnowRegion snow;
    uint8_t paperPage; // Override the default floor of the overlay.
} RoomDescription;

extern const unsigned roomIdLimit;
FieldBank roomAudioBank(RoomId room);
const RoomDescription *roomDescription(RoomId room);

#endif
