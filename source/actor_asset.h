#ifndef SH1_ACTOR_ASSET_H
#define SH1_ACTOR_ASSET_H

#include <stdbool.h>
#include <stdio.h>
#include "actor.h"

enum { ActorVertexLimit = 384 };
typedef struct {
    unsigned boneCount, rotationCount, translationCount, translationShift;
    unsigned frameCount, frameBytes;
    int rootYBias;
    unsigned textureWidth, textureHeight, paletteMask, variantBits;
} ActorAssetFormat;

typedef struct {
    ActorRig rig;
    const int8_t *motion;
    const ActorVertex *vertices;
    const ActorBatch *batches;
    const ActorCorner *corners;
    unsigned vertexCount, batchCount, frameBytes;
    void *storage;
} ActorAsset;

bool actorReadAsset(FILE *file, ActorAsset *asset, const ActorAssetFormat *format,
                    unsigned vertexCount, unsigned batchCount, unsigned cornerCount);
void actorReleaseAsset(ActorAsset *asset);

static inline const int8_t *actorKeyframe(const ActorAsset *asset, unsigned index)
{
    return asset->motion+index*asset->frameBytes;
}

#endif
