// SPDX-License-Identifier: GPL-3.0-only
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "scene_model.h"
#include "room.h"

enum { MaxBones = 26 }; // COC.ANM uses 25 rotations and a root.

void sceneModelRelease(SceneModel *model)
{
    actorReleaseAsset(&model->actor);
}

bool sceneModelLoad(SceneModel *model, FILE *file, const char tag[4], unsigned frames, unsigned variants, unsigned slot)
{
    const ActorAssetFormat format = {18,17,1,2,frames,156,255,256,128,15,variants};
    return sceneModelRead(model,file,tag,&format,10,slot,false);
}

bool sceneModelRead(SceneModel *model, FILE *file, const char tag[4], const ActorAssetFormat *format,
                    unsigned paletteCount, unsigned slot, bool transparent)
{
    if (format->boneCount > MaxBones || !paletteCount || paletteCount > EnemyPaletteSlotRows ||
        format->paletteMask != 15 || format->textureHeight != 128 ||
        (format->textureWidth != 128 && format->textureWidth != 256)) return false;
    struct { char magic[4]; uint16_t vertices, batches; uint32_t corners; } h;
    if (fread(&h, sizeof h, 1, file) != 1 || memcmp(h.magic,tag,4) ||
        !actorReadAsset(file, &model->actor, format, h.vertices, h.batches, h.corners)) return false;
    for (unsigned i = 0; i < model->actor.batchCount; i++)
        if ((model->actor.batches[i].palette & 15) >= paletteCount) return false;
    unsigned bytes = format->textureWidth*64;
    uint16_t palettes[EnemyPaletteSlotRows*16];
    uint8_t *skin = malloc(bytes);
    bool ok = skin && fread(palettes,TexturePaletteBytes,paletteCount,file) == paletteCount &&
              fread(skin,bytes,1,file) == 1 && fgetc(file) == EOF && !ferror(file) &&
              uploadEnemyTexture(slot,skin,bytes,palettes,paletteCount*TexturePaletteBytes,&model->texture);
    free(skin);
    unsigned width = format->textureWidth == 128 ? TEXTURE_SIZE_128 : TEXTURE_SIZE_256;
    model->textureFormat = (width<<20) | (TEXTURE_SIZE_128<<23) | (GL_RGB16<<26) |
                           (transparent ? GL_TEXTURE_COLOR0_TRANSPARENT : 0);
    return ok;
}

void sceneModelDraw(const SceneModel *model, CameraVector p, int heading, unsigned frame,
                    unsigned next, unsigned hidden, unsigned fog, unsigned color)
{
    sceneModelDrawLayer(model,p,heading,frame,next,hidden,fog,color,NULL);
}

void sceneModelDrawLayer(const SceneModel *model, CameraVector p, int heading, unsigned frame,
                         unsigned next, unsigned hidden, unsigned fog, unsigned color, const ActorPoseLayer *layer)
{
    static ActorMatrix matrices[MaxBones];
    ActorFrame motion = {actorKeyframe(&model->actor,frame>>12), actorKeyframe(&model->actor,next), frame&4095};
    actorBuildPose(matrices, &model->actor.rig, motion, layer);
    sceneModelDrawPose(model,p,heading,matrices,hidden,fog,color);
}

void sceneModelDrawPose(const SceneModel *model, CameraVector p, int heading, const ActorMatrix *matrices,
                        unsigned hidden, unsigned fog, unsigned color)
{
    static ActorPosition positions[ActorVertexLimit];
    actorSkinVertices(positions, matrices, model->actor.vertices, model->actor.vertexCount);
    RoomOrigin origin = roomOrigin();
    glPushMatrix();
    glTranslatef32((p.x-origin.x)/2, -p.y/2, (origin.z-p.z)/2);
    glRotateYi(-8*heading);
    GFX_TEX_FORMAT = (model->texture.offset>>3) | model->textureFormat;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    glColor(color);
    actorSubmitMesh(positions,model->actor.corners,model->actor.batches,model->actor.batchCount,model->texture.firstPalette,15,hidden);
    glPopMatrix(1);
}
