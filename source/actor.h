#ifndef SH1_ACTOR_H
#define SH1_ACTOR_H

#include <stdint.h>

typedef struct { int8_t parent, rotation, translation, offset[3]; } ActorBone;
typedef struct { int16_t xyz[3]; uint16_t bone; } ActorVertex;
typedef struct { uint16_t vertex; uint8_t u, v; } ActorCorner;
typedef struct { uint8_t palette, sides; uint16_t count; } ActorBatch;
typedef struct { int16_t r[3][3]; int t[3]; } ActorMatrix;
typedef struct { int16_t xyz[3]; } ActorPosition;

typedef struct {
    const ActorBone *bones;
    unsigned boneCount, rotationOffset, translationShift;
    int translationYBias;
} ActorRig;
typedef struct {
    const int8_t *first, *next;
    int fraction;
} ActorFrame;
// Optional post-rotations in ascending bone order, terminated by bone zero.
typedef struct { unsigned bone; int16_t column[3][3]; } ActorRotation;
typedef struct {
    ActorFrame frame;
    unsigned lastBone;
    int weight;
    const ActorRotation *extra;
} ActorPoseLayer;

_Static_assert(sizeof(ActorBone) == 6 && sizeof(ActorVertex) == 8 &&
               sizeof(ActorCorner) == 4 && sizeof(ActorBatch) == 4, "actor asset layout");

static inline int actorDot(const int16_t a[3], const int16_t b[3])
{
    return (a[0]*b[0]+a[1]*b[1]+a[2]*b[2]) >> 12;
}

void actorBuildPoseFrom(ActorMatrix *pose, const ActorRig *rig, ActorFrame frame,
                        const ActorPoseLayer *layer, const ActorMatrix *root);
static inline void actorBuildPose(ActorMatrix *pose, const ActorRig *rig, ActorFrame frame,
                                  const ActorPoseLayer *layer)
{
    actorBuildPoseFrom(pose, rig, frame, layer, 0);
}
void actorSkinVertices(ActorPosition *positions, const ActorMatrix *pose,
                       const ActorVertex *vertices, unsigned count);
void actorSubmitMesh(const ActorPosition *positions, const ActorCorner *corners,
                     const ActorBatch *batches, unsigned batchCount, unsigned firstPalette,
                     unsigned paletteMask, unsigned hiddenMeshes);

#endif
