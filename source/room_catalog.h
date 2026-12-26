#ifndef SH1_ROOM_CATALOG_H
#define SH1_ROOM_CATALOG_H

#include "environment.h"
#include "particles.h"
#include "field_audio.h"
#include "vram_layout.h"

typedef struct {
    MapOverlay overlay;
    FieldBank audio;
    EnvironmentPair environment;
    const char *asset; // NULL reuses the base geometry.
} RoomVariant;

typedef struct {
    const char *asset;
    MapOverlay overlay;
    const RoomVariant *restored;
    const char *enemyAssets[EnemyTextureSlots];
    const char *messages;
    const char *pickups; // Optional event-ordered pickup bank.
    const char *format; // SHM2 by default for non-sector rooms.
    RoomStorage storage;
    FieldBank audio;
    RoomId sharedLayout;
    bool afterSplitHead;
    uint16_t features;
    RoomId sceneFrom;
    RoomEntryScene entryScene;
    EnvironmentPair environment; // Optional explicit world-object preset pair.
    int16_t lightOrigin[3]; // Room-local Q8, for a fixed source.
    SnowRegion snow;
    uint8_t paperPage; // Override the default floor of the overlay.
} RoomDescription;

extern const unsigned roomIdLimit;
EnvironmentPair roomEnvironmentPair(const RoomDescription *info);
FieldBank roomAudioBank(RoomId room);
const RoomDescription *roomDescription(RoomId room);

#endif
