#include <stdlib.h>
#include "actor_asset.h"

bool actorReadAsset(FILE *file, ActorAsset *asset, const ActorAssetFormat *f,
                    unsigned vertexCount, unsigned batchCount, unsigned cornerCount)
{
    if (!f->boneCount || f->boneCount > 32 || !f->frameCount || f->frameCount > 2048 ||
        !f->rotationCount || f->rotationCount > f->boneCount || f->translationCount > f->boneCount ||
        f->translationShift > 4 || f->frameBytes > 512 ||
        f->rotationCount*9+f->translationCount*3 > f->frameBytes ||
        !vertexCount || vertexCount > ActorVertexLimit || !batchCount || batchCount > 64 ||
        !cornerCount || cornerCount > 4096)
        return false;

    size_t boneBytes = f->boneCount*sizeof(ActorBone);
    size_t motionBytes = f->frameCount*f->frameBytes;
    size_t meshStart = (boneBytes+motionBytes+1)&~(size_t)1;
    size_t cornerStart = meshStart+vertexCount*sizeof(ActorVertex)+batchCount*sizeof(ActorBatch);
    uint8_t *storage = malloc(cornerStart+cornerCount*sizeof(ActorCorner));
    if (!storage) return false;
    ActorBone *bones = (ActorBone *)storage;
    int8_t *motion = (int8_t *)(storage+boneBytes);
    ActorVertex *vertices = (ActorVertex *)(storage+meshStart);
    ActorBatch *batches = (ActorBatch *)(vertices+vertexCount);
    ActorCorner *corners = (ActorCorner *)(storage+cornerStart);

    bool valid = fread(bones, boneBytes, 1, file) == 1 && fread(motion, motionBytes, 1, file) == 1 &&
                 fread(vertices, sizeof *vertices, vertexCount, file) == vertexCount;
    for (unsigned i = 1; valid && i < f->boneCount; i++) {
        const ActorBone *bone = &bones[i];
        valid = bone->parent >= 0 && (unsigned)bone->parent < i &&
                bone->rotation >= 0 && (unsigned)bone->rotation < f->rotationCount &&
                bone->translation >= -1 && bone->translation < (int)f->translationCount;
    }
    for (unsigned i = 0; valid && i < vertexCount; i++)
        valid = vertices[i].bone < f->boneCount;

    unsigned corner = 0;
    for (unsigned i = 0; valid && i < batchCount; i++) {
        ActorBatch *batch = &batches[i];
        if (fread(batch, sizeof *batch, 1, file) != 1) {
            valid = false;
            break;
        }
        unsigned variant = batch->palette & ~f->paletteMask;
        valid = !(variant & ~f->variantBits) && !(variant & (variant-1)) &&
                (batch->sides == 3 || batch->sides == 4) && batch->count &&
                batch->count%batch->sides == 0 && batch->count <= cornerCount-corner &&
                fread(corners+corner, sizeof *corners, batch->count, file) == batch->count;
        if (valid) corner += batch->count;
    }
    valid = valid && corner == cornerCount;
    for (unsigned i = 0; valid && i < cornerCount; i++)
        valid = corners[i].vertex < vertexCount && corners[i].u < f->textureWidth && corners[i].v < f->textureHeight;
    if (!valid) {
        free(storage);
        return false;
    }

    actorReleaseAsset(asset);
    *asset = (ActorAsset){.rig = {bones, f->boneCount, 3*f->translationCount, f->translationShift, f->rootYBias},
                          .motion = motion, .vertices = vertices, .batches = batches, .corners = corners,
                          .vertexCount = vertexCount, .batchCount = batchCount,
                          .frameBytes = f->frameBytes, .storage = storage};
    return true;
}

void actorReleaseAsset(ActorAsset *asset)
{
    free(asset->storage);
    *asset = (ActorAsset){0};
}
