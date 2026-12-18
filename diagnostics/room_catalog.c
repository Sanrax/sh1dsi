#include <assert.h>
#include "room_catalog.h"

static bool restored;
bool arenaCleared(void) { return restored; }

static void present(const char *name)
{
    char path[64];
    assert(name && snprintf(path, sizeof path, "%s.dat", name) < (int)sizeof path);
    FILE *file = fopen(path, "rb");
    assert(file && fgetc(file) != EOF && !fclose(file));
}

int main(void)
{
    bool used[MapOverlayCount] = {0};
    assert(roomOverlay(0) == MapNoOverlay && roomOverlay(roomIdLimit) == MapNoOverlay);
    assert(!roomAssetName(0) && !roomEnemyAsset(MusicRoom, EnemyTextureSlots));
    unsigned rooms = 0, variants = 0, overlays = 0;
    for (unsigned i = 0; i < roomIdLimit; i++) {
        const RoomDescription *info = roomDescription(i);
        if (!info) continue;
        rooms++;
        for (unsigned j = 0; j < 2; j++) {
            restored = j;
            const RoomVariant *alt = restored ? info->restored : NULL;
            unsigned map = roomOverlay(i);
            assert(map < MapOverlayCount && map == (alt ? alt->overlay : info->overlay));
            used[map] = true;
            assert(roomAudioBank(i) == (alt ? alt->audio : info->audio));
            present(roomAssetName(i));
            if (info->pickups) present(info->pickups);
            for (unsigned slot = 0; slot < EnemyTextureSlots; slot++) {
                const char *asset = roomEnemyAsset(i, slot);
                if (asset) present(asset);
            }
            if (alt) variants++;
        }
        assert(!info->sharedLayout || roomDescription(info->sharedLayout));
        if (info->entryScene) {
            assert(info->sceneFrom ? roomDescription(info->sceneFrom) != NULL : info->entryScene == RoomSceneOpening);
            assert(roomEntryScene(info->sceneFrom, i) == info->entryScene);
            assert(roomEntryScene(info->sceneFrom ? 0 : MusicRoom, i) == RoomSceneNone);
        }
    }
    FILE *file = fopen("camera.dat", "rb");
    assert(file);
    CameraRoads roads;
    for (unsigned map = 0; map <= MapOverlayCount; map++) {
        rewind(file);
        bool expected = map < MapOverlayCount && used[map];
        assert(cameraLoadRoads(file, map, &roads) == expected);
        assert((roads.count != 0) == expected);
        overlays += expected;
    }
    assert(!fclose(file));
    printf("Verified %u room descriptors, %u restored variants and %u camera overlays.\n", rooms, variants, overlays);
}
