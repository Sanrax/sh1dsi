// SPDX-License-Identifier: GPL-3.0-only
// Animation interpolation adapted from Anim_BonesUpdate.
// Copyright (C) 2026 shdecompilations
#include "actor.h"

#ifdef ARM9
#include <nds.h>
ARM_CODE
#endif
void actorBuildPose(ActorMatrix *pose, const ActorRig *rig, ActorFrame frame, const ActorPoseLayer *layer)
{
    pose[0] = (ActorMatrix){.r = {{4096,0,0}, {0,4096,0}, {0,0,4096}}};
    for (unsigned i = 1; i < rig->boneCount; i++) {
        const ActorBone *bone = &rig->bones[i];
        const ActorMatrix *parent = &pose[(unsigned)bone->parent];
        int16_t columns[3][3], translation[3];
        int positionOffset = 3*bone->translation;
        unsigned rotationOffset = rig->rotationOffset+9*bone->rotation;
        int layerWeight = layer && i <= layer->lastBone ? layer->weight : 0;
        for (unsigned axis = 0; axis < 3; axis++) {
            if (positionOffset < 0) {
                translation[axis] = 4*bone->offset[axis];
            } else {
                unsigned n = positionOffset+axis;
                translation[axis] = 4*frame.first[n]+((frame.next[n]-frame.first[n])*frame.fraction >> 10);
                if (axis == 1) translation[axis] -= rig->translationYBias;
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
    }
}
