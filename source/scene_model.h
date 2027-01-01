#ifndef SH1_SCENE_MODEL_H
#define SH1_SCENE_MODEL_H

#include "actor_asset.h"
#include "camera.h"
#include "vram_layout.h"

typedef struct {
    ActorAsset actor;
    ActorTextureRegion texture;
    unsigned textureFormat;
} SceneModel;

bool sceneModelRead(SceneModel *model, FILE *file, const char tag[4], const ActorAssetFormat *format,
                    unsigned paletteCount, unsigned slot, bool transparent);
bool sceneModelLoad(SceneModel *model, FILE *file, const char tag[4], unsigned frames, unsigned variants, unsigned slot);
void sceneModelRelease(SceneModel *model);
void sceneModelDraw(const SceneModel *model, CameraVector p, int heading, unsigned frame,
                    unsigned next, unsigned hidden, unsigned fog, unsigned color);
void sceneModelDrawLayer(const SceneModel *model, CameraVector p, int heading, unsigned frame,
                         unsigned next, unsigned hidden, unsigned fog, unsigned color, const ActorPoseLayer *layer);
void sceneModelDrawPose(const SceneModel *model, CameraVector p, int heading, const ActorMatrix *matrices,
                        unsigned hidden, unsigned fog, unsigned color);

#endif
