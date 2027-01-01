// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 sharedFunc_800D7560, 800D7B14, 800D7EBC and 800D82B8.
// Copyright (C) 2026 shdecompilations
#include <limits.h>
#include <nds.h>
#include "air_pose.h"

static int mul(int a, int b) { return (a*b)>>12; }

// libkmath.s Math_RotMatrixZxyNegGte. Keep the sum/difference angles
// and truncation towards zero after the GTE multiply-accumulates.
static ActorMatrix orientation(const AirScreamer *a)
{
    int x = -8*a->rotation.x, y = -8*a->rotation.y, z = -8*a->rotation.z;
    int sx = sinLerp(x), cx = cosLerp(x);
    int sp = mul(sinLerp(z+y),4096+sx), cp = mul(cosLerp(z+y),4096+sx);
    int sm = mul(sinLerp(z-y),sx-4096), cm = mul(cosLerp(z-y),4096-sx);
    ActorMatrix m = {.r={
        {(cm+cp)/2,(sp-sm)/2,mul(cx,-sinLerp(y))},
        {mul(cx,-sinLerp(z)),mul(cx,cosLerp(z)),sx},
        {(sp+sm)/2,(cm-cp)/2,mul(cx,cosLerp(y))}
    }};
    // MAP2_S00 vectors 0x800EEAF4 and 0x800EEB04.
    int scale = a->mode == 3 ? 4608 : (a->flags & (1<<12)) ? 3584 : 4096;
    if (scale != 4096)
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) m.r[i][j] = mul(m.r[i][j],scale);
    return m;
}

static ActorRotation diagonal(unsigned bone, int angle, int sign)
{
    int c = cosLerp(angle*8), s = sign*mul(sinLerp(angle*8),2896);
    int u = (4096+c)/2, v = (4096-c)/2;
    return (ActorRotation){bone,{{c,s,-s},{-s,u,v},{s,v,u}}};
}

// func_800805BC transforms the local Q8 vector before converting to Q12.
static CombatPoint point(const AirPose *pose, const AirAttachment *p)
{
    const ActorMatrix *bone = &pose->bones[p->bone];
    return (CombatPoint){
        pose->origin.x+16*(bone->t[0]+actorDot(bone->r[0],p->local)),
        pose->origin.y+16*(bone->t[1]+actorDot(bone->r[1],p->local)),
        pose->origin.z+16*(bone->t[2]+actorDot(bone->r[2],p->local))
    };
}

static CombatPoint midpoint(CombatPoint a, CombatPoint b)
{
    return (CombatPoint){(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2};
}

CombatAim airStrikeAim(const AirPose *pose, const AirTracks *tracks, bool scratch)
{
    const AirAttachment *p = tracks->points+(scratch ? 3 : 1);
    CombatPoint from = point(pose,p), to = point(pose,p+1);
    if (scratch) {
        from = midpoint(from,point(pose,p+2));
        to = midpoint(to,point(pose,p+3));
    }
    return combatAimAt(from,to);
}

static void bounds(AirPose *pose, AirScreamer *a, const AirTracks *tracks)
{
    int posture = airPosture(a);
    const int16_t *shape = tracks->stationary[posture];
    int top = INT_MAX, bottom = INT_MIN, squared = 0;
    int radius = 0, base = shape[0];
    if (posture) {
        for (int i = 7; i < 16; i++) {
            CombatPoint p = point(pose,&tracks->points[i]);
            int dx = p.x-a->pos.x, dz = p.z-a->pos.z, dy = p.y-a->pos.y;
            int d = mul(dx,dx)+mul(dz,dz);
            if (d > squared) squared = d;
            if (dy < top) top = dy;
            if (dy > bottom) bottom = dy;
        }
        radius = sqrt32(squared<<12)>>1;
    } else {
        top = bottom = 0;
    }
    int center = (bottom+top)/2;
    top += (top-center)>>2;
    bottom += (bottom-center)>>2;
    if (a->mode == 3) {
        base = mul(base,4608);
        radius = mul(radius,4608);
    }
    if (a->flags & (1<<12)) {
        base = mul(base,3584);
        radius = mul(radius,3584);
    }
    a->top = top;
    a->bottom = bottom;
    a->radius = shape[1];
    pose->aimY = a->pos.y+center;
    pose->shape.body = (CombatCylinder){a->pos.x,a->pos.z,a->pos.y+top,a->pos.y+base,a->radius};
    pose->shape.hit = (CombatCylinder){a->pos.x,a->pos.z,a->pos.y+top,a->pos.y+bottom,radius};
}

void airBuildPose(AirPose *pose, AirScreamer *a, const ActorAsset *asset,
                  const AirTracks *tracks, bool centered)
{
    int yaw = a->rotation.y*8;
    int x = a->pos.x, z = a->pos.z;
    if (!centered) {
        x += mul(sinLerp(yaw),-696);
        z += mul(cosLerp(yaw),-696);
    }
    pose->origin = (CombatPoint){x&~15,a->pos.y&~15,z&~15};
    ActorMatrix root = orientation(a);
    const ActorMotion *m = &a->anim;
    ActorFrame frame = {actorKeyframe(asset,m->drawFrame>>12),actorKeyframe(asset,m->drawNext),m->drawFrame&4095};
    // BIRD.ANM joints 1, 9, 10, 2 after ordered_rig.
    ActorRotation extra[5];
    if (a->bend) {
        int angle = mul(a->bend,1228)*8;
        int c = cosLerp(angle), s = sinLerp(angle);
        extra[0] = diagonal(1,mul(a->bend,819),1);
        extra[1] = diagonal(2,a->bend>>1,1);
        extra[2] = (ActorRotation){3,{{c,0,-s},{0,4096,0},{s,0,c}}};
        extra[3] = diagonal(10,mul(a->bend,819),-1);
        extra[4].bone = 0;
    }
    ActorPoseLayer layer = {.extra=extra};
    actorBuildPoseFrom(pose->bones,&asset->rig,frame,a->bend ? &layer : NULL,&root);
    bounds(pose,a,tracks);
}
