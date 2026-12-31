// SPDX-License-Identifier: GPL-3.0-only
// USA MAP_EVENTS button-activated SysState_ReadMessage entries.
#include "field_message.h"
#include "cinematic.h"
#include "pickup.h"

typedef struct {
    int32_t x, z;
    uint32_t offset;
    uint16_t required, complete;
    uint8_t heading, width; // Zero width uses TouchFacing instead of TouchObbFacing.
    uint16_t event;
} Notice;

_Static_assert(sizeof(Notice) == 20, "field notice layout");
static Notice notices[32];
static unsigned count;
static const char *bank;

bool fieldMessageLoad(const char *asset, FieldEventAsset open)
{
    count = 0;
    bank = asset;
    if (!asset) return true;
    FILE *file = open(asset);
    if (!file) return false;
    struct { char magic[4]; uint32_t entries; } h;
    bool ok = fread(&h,sizeof h,1,file) && !memcmp(h.magic,"SHN3",4) &&
              h.entries && h.entries <= sizeof notices/sizeof *notices &&
              fread(notices,sizeof *notices,h.entries,file) == h.entries && !fseek(file,0,SEEK_END);
    long size = ftell(file);
    fclose(file);
    if (!ok || size < 0) return false;
    for (unsigned i = 0; i < h.entries; i++) {
        const Notice *n = notices+i;
        if (n->offset < sizeof h+h.entries*sizeof *n || n->offset >= (unsigned long)size ||
            (i && n->event <= notices[i-1].event) || (!n->width && n->heading) || n->required >= GameEventWords*32 || n->complete >= GameEventWords*32 ||
            n->x < -512*4096 || n->x > 512*4096 || n->z < -512*4096 || n->z > 512*4096)
            return false;
    }
    count = h.entries;
    return true;
}

bool fieldMessageInspect(FieldEventAsset open, const GameState *state, FieldInteraction *result)
{
    for (unsigned i = 0; i < count; i++) {
        const Notice *n = notices+i;
        if ((n->required && !gameEvent(state,n->required)) ||
            (n->complete && gameEvent(state,n->complete))) continue;
        if (!(n->width ? playerFacingMapEdge(n->x,n->z,n->heading,n->width) :
                         playerFacingPoint(n->x,n->z))) continue;
        if (pickupPrecedes(n->event)) return false;
        FILE *file = open(bank);
        bool ok = file && !fseek(file,n->offset,SEEK_SET) && cinematicMessage(file);
        if (file) fclose(file);
        if (ok) playerStopMovement();
        *result = (FieldInteraction){.handled=true, .changed=ok, .resetClock=true,
                                   .error=ok ? NULL : "Missing or invalid inspection message."};
        return true;
    }
    return false;
}
