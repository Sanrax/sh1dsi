typedef struct {
    unsigned char hasData, count;
    struct { unsigned short width, bytes, rows; } pages[2];
} AtlasLayout;
#define ROOM_ASSET_TABLES
#include "room_asset.h"
#include "player.h"
#include "pickup.h"
#include "statue.h"
#include "locker_body.h"
#include "boiler_gate.h"
#include "arena.h"

_Static_assert(sizeof(RoomHeader) == RoomHeaderBytes && sizeof(Page) == RoomPageBytes,
               "room section layout");

bool roomAssetRead(RoomInput *input, RoomId room, long bytes, RoomHeader *h,
                   Page pages[RoomPageLimit], RoomLayout *layout)
{
    const RoomDescription *info = roomDescription(room);
    if (!info || bytes < (long)sizeof *h || roomRead(h, sizeof *h, 1, input) != 1 ||
        memcmp(h->magic, ROOM_MAGIC, 4) || h->room != (info->sharedLayout ? info->sharedLayout : room) ||
        !h->pages || h->pages > RoomPageLimit || !h->batches || h->batches > RoomBatchLimit ||
        !h->scenePages || h->scenePages > h->pages || h->pageSplit >= h->scenePages ||
        h->textureBytes > 2*TextureBankBytes || (h->textureBytes & 7) ||
        h->paletteBytes > HarryFirstPalette*TexturePaletteBytes || h->paletteBytes % TexturePaletteBytes ||
        h->bankDKiB != ((info->features & RoomFeatureChurch) ? ChurchItemOffset/1024 : TextureBankBytes/1024) ||
        h->originX < -1024*256 || h->originX > 1024*256 ||
        h->originZ < -1024*256 || h->originZ > 1024*256)
        return false;
    bool street = info->storage != RoomFlat;
    if (street) {
        if (bytes > SectorByteLimit || !h->pageSplit ||
            (h->flags & ~(RoomNormals | RoomHeightCylinders)) != RoomEdgeHeights) return false;
    } else if (!(h->flags & RoomNormals) ||
               (h->flags & ~(RoomNormals | RoomWideVertices | RoomEdgeHeights | RoomFloorPlanes | RoomGroundPlanes)) ||
               ((h->flags & RoomGroundPlanes) && !(h->flags & RoomFloorPlanes))) return false;

    unsigned kind = h->room < sizeof requiredResource ? requiredResource[h->room] : ResourceNone;
    if (kind == ResourceBoiler && arenaCleared()) kind = ResourceGordon;
    if (h->resource != kind || (kind == ResourceArena && h->scenePages != 3)) return false;
    const AtlasLayout *atlas = &atlasLayouts[kind];
    if (h->pages != h->scenePages + atlas->count || (atlas->count && (info->pickups || h->pageSplit)) ||
        h->end[EndTextures] != sizeof *h + h->pages*sizeof(Page) + h->textureBytes + h->paletteBytes ||
        h->end[EndCollision] <= h->end[EndTextures] ||
        h->end[EndResources] < h->end[EndCollision] ||
        (h->end[EndResources] != h->end[EndCollision]) != atlas->hasData ||
        h->end[EndProps] <= h->end[EndResources] || h->end[EndGeometry] <= h->end[EndProps] ||
        h->end[EndGeometry] != (unsigned long)bytes ||
        roomRead(pages, sizeof(Page), h->pages, input) != h->pages) return false;

    unsigned scene = atlas->count ? pages[h->scenePages].offset : h->textureBytes;
    unsigned split = h->pageSplit ? pages[h->pageSplit].offset : scene;
    if (scene > h->textureBytes || split > scene || split > HarryTextureOffset ||
        scene-split > h->bankDKiB*1024u ||
        h->textureBytes-scene > TextureBankBytes-HarryTextureOffset-HarryTextureBytes) return false;
    unsigned next = scene;
    for (unsigned i = 0; i < h->pages; i++) {
        const Page *p = &pages[i];
        if ((p->offset & 7) || !p->palettes ||
            p->firstPalette > h->paletteBytes/TexturePaletteBytes ||
            p->palettes > h->paletteBytes/TexturePaletteBytes-p->firstPalette) return false;
        if (i >= h->scenePages) {
            unsigned j = i-h->scenePages;
            if (p->width != atlas->pages[j].width || p->offset != next ||
                p->palettes != atlas->pages[j].rows) return false;
            next += atlas->pages[j].bytes;
        } else {
            unsigned limit = i < h->pageSplit ? split : scene;
            if ((p->width != 128 && p->width != 256) || p->offset > limit ||
                p->width*128u > limit-p->offset ||
                (h->pageSplit && i >= h->pageSplit && p->offset < split)) return false;
        }
    }
    *layout = (RoomLayout){scene, split, TextureBankBytes-(h->textureBytes-scene),
                           {16*h->originX, 16*h->originZ}};
    return next == h->textureBytes;
}

// The enclosing section delimits these existing overlay readers. Indexed
// and streamed blocks never open a file from prefetched memory.
bool roomAssetResources(FILE *file, unsigned resource, const Page *atlas, unsigned itemOffset)
{
    if (resource >= ResourceCount) return false;
    if (!atlasLayouts[resource].hasData) return true;
    if (!file) return false;
    unsigned palette = atlasLayouts[resource].count ? atlas->firstPalette : 0;
    switch (resource) {
    case ResourceLatch: return latchLoad(file);
    case ResourceBoiler: return boilerLoad(file);
    case ResourceTower: return towerDoorLoad(file);
    case ResourceLadder: return playerLoadLadder(file, true);
    case ResourceDrain:
        return playerLoadGesture(file, 47, 89, 10) && playerLoadDrainAnimation(file) &&
               pickupLoad(file, ClassroomKey, itemOffset, palette);
    case ResourceLocker:
        return playerLoadDrainAnimation(file) && pickupLoad(file, LibraryReserveKey, itemOffset, palette) &&
               lockerBodyLoad(file);
    case ResourceGordon:
        return playerLoadDrainAnimation(file) && pickupLoad(file, GordonKey, itemOffset, palette);
    case ResourceLift: return boilerGateLoad(file) && arenaLoadLift(file);
    case ResourceArena: return arenaLoad(file);
    case ResourceAmmunition:
        return pickupLoad(file, BasementAmpoule, itemOffset, palette) &&
               pickupLoad(file, BasementShells, itemOffset, palette+1);
    case ResourceShotgun:
        return playerLoadShotgunAnimation(file) && pickupLoad(file, RestroomShotgun, itemOffset, palette);
    case ResourceSilver: return pickupLoad(file, SilverMedallion, itemOffset, palette);
    case ResourceMedicine:
        return pickupLoad(file, HealthDrink, itemOffset, palette+1) &&
               pickupLoad(file, FirstAidKit, itemOffset, palette);
    case ResourceLobby:
        return pickupLoad(file, LobbyKit, itemOffset, palette) &&
               pickupLoad(file, LobbyBullets, itemOffset, palette+1) && lobbyFanLoad(file);
    case ResourceCard:
        return pickupLoad(file, PictureCard, itemOffset, palette) && pickupLoadScatteredCards(file);
    case ResourceBall: return pickupLoad(file, RubberBall, itemOffset, palette);
    case ResourceChemical:
        return pickupLoad(file, Chemical, itemOffset, palette) && pickupLoadEmptyShelf(file);
    case ResourceStatue:
        return playerLoadPour(file) && statueLoad(file, atlas[1].offset, atlas[1].firstPalette) &&
               pickupLoad(file, GoldMedallion, itemOffset, palette) && pickupLoadEmptyHand(file);
    default: return false;
    }
}
