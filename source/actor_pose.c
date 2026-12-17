// SPDX-License-Identifier: GPL-3.0-only
// Animation interpolation adapted from Anim_BonesUpdate.
// Copyright (C) 2026 shdecompilations
#include "actor.h"

#ifdef ARM9
#include <nds.h>
ARM_CODE
#endif
void actorBuildPoseFrom(ActorMatrix *pose, const ActorRig *rig, ActorFrame frame,
                        const ActorPoseLayer *layer, const ActorMatrix *root)
{
    pose[0] = root ? *root : (ActorMatrix){.r = {{4096,0,0}, {0,4096,0}, {0,0,4096}}};
    const ActorRotation *extra = layer ? layer->extra : 0;
    int translationScale = 1 << rig->translationShift;
    for (unsigned i = 1; i < rig->boneCount; i++) {
        const ActorBone *bone = &rig->bones[i];
        const ActorMatrix *parent = &pose[(unsigned)bone->parent];
        int16_t columns[3][3], translation[3];
        int positionOffset = 3*bone->translation;
        unsigned rotationOffset = rig->rotationOffset+9*bone->rotation;
        int layerWeight = layer && i <= layer->lastBone ? layer->weight : 0;
        for (unsigned axis = 0; axis < 3; axis++) {
            if (positionOffset < 0) {
                translation[axis] = translationScale*bone->offset[axis];
            } else {
                unsigned n = positionOffset+axis;
                translation[axis] = translationScale*frame.first[n]+
                                    ((frame.next[n]-frame.first[n])*frame.fraction >> (12-rig->translationShift));
                if (axis == 1 && !positionOffset) translation[axis] -= rig->translationYBias;
            }
            for (unsigned col = 0; col < 3; col++) {
                unsigned n = rotationOffset+3*col+axis;
                int value = 32*frame.first[n]+((frame.next[n]-frame.first[n])*frame.fraction >> 7);
                if (layerWeight) {
                    int overlay = 32*layer->frame.first[n]+
                                  ((layer->frame.next[n]-layer->frame.first[n])*layer->frame.fraction >> 7);
                    value += (overlay-value)*layerWeight >> 12;
                }
                columns[axis][col] = value;
            }
        }
        for (unsigned axis = 0; axis < 3; axis++) {
            pose[i].t[axis] = parent->t[axis]+actorDot(parent->r[axis], translation);
            for (unsigned col = 0; col < 3; col++)
                pose[i].r[axis][col] = actorDot(parent->r[axis], columns[col]);
        }
        // Bone_ExtraRotationSet changes orientation before evaluating children.
        if (extra && i == extra->bone) {
            for (unsigned axis = 0; axis < 3; axis++) {
                int16_t *row = pose[i].r[axis];
                const int16_t src[] = {row[0],row[1],row[2]};
                for (unsigned col = 0; col < 3; col++)
                    row[col] = actorDot(src, extra->column[col]);
            }
            extra++;
        }
    }
}

#ifdef ARM9
ARM_CODE
#endif
void actorSkinVertices(ActorPosition *positions, const ActorMatrix *pose,
                       const ActorVertex *vertices, unsigned count)
{
    for (unsigned i = 0; i < count; i++) {
        const ActorVertex *v = &vertices[i];
        const ActorMatrix *m = &pose[v->bone];
        positions[i].xyz[0] = 8*(m->t[0]+actorDot(m->r[0], v->xyz));
        positions[i].xyz[1] = -8*(m->t[1]+actorDot(m->r[1], v->xyz));
        positions[i].xyz[2] = -8*(m->t[2]+actorDot(m->r[2], v->xyz));
    }
}
