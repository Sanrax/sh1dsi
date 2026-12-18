// SPDX-License-Identifier: GPL-3.0-only
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "scene_model.h"
#include "room.h"

enum { Bones = 18, Skin = 16384, Palettes = 10 };

void sceneModelRelease(SceneModel *model)
{
    actorReleaseAsset(&model->actor);
}

bool sceneModelLoad(SceneModel *model, FILE *file, const char tag[4], unsigned frames, unsigned variants)
{
    const ActorAssetFormat format = {Bones,17,1,2,frames,156,255,256,128,15,variants};
    struct { char magic[4]; uint16_t vertices, batches; uint32_t corners; } h;
    if (fread(&h, sizeof h, 1, file) != 1 || memcmp(h.magic,tag,4) ||
        !actorReadAsset(file, &model->actor, &format, h.vertices, h.batches, h.corners)) return false;
    for (unsigned i = 0; i < model->actor.batchCount; i++)
        if ((model->actor.batches[i].palette & 15) >= Palettes) return false;
    // The first enemy slot is free during these scenes. Scenery can use all of D.
    uint16_t palettes[Palettes*16];
    uint8_t *skin = malloc(Skin);
    bool ok = skin && fread(palettes,sizeof palettes,1,file) == 1 && fread(skin,Skin,1,file) == 1 &&
              fgetc(file) == EOF && !ferror(file) &&
              uploadEnemyTexture(0,skin,Skin,palettes,sizeof palettes,&model->texture);
    free(skin);
    return ok;
}

void sceneModelDraw(const SceneModel *model, CameraVector p, int heading, unsigned frame,
                    unsigned next, unsigned hidden, unsigned fog, unsigned color)
{
    ActorMatrix matrices[Bones];
    static ActorPosition positions[ActorVertexLimit];
    ActorFrame motion = {actorKeyframe(&model->actor,frame>>12), actorKeyframe(&model->actor,next), frame&4095};
    actorBuildPose(matrices, &model->actor.rig, motion, NULL);
    actorSkinVertices(positions, matrices, model->actor.vertices, model->actor.vertexCount);
    RoomOrigin origin = roomOrigin();
    glPushMatrix();
    glTranslatef32((p.x-origin.x)/2, -p.y/2, (origin.z-p.z)/2);
    glRotateYi(-8*heading);
    GFX_TEX_FORMAT = (model->texture.offset>>3) | (TEXTURE_SIZE_256<<20) | (TEXTURE_SIZE_128<<23) | (GL_RGB16<<26);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    glColor(color);
    actorSubmitMesh(positions,model->actor.corners,model->actor.batches,model->actor.batchCount,model->texture.firstPalette,15,hidden);
    glPopMatrix(1);
}
