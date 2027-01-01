// SPDX-License-Identifier: GPL-3.0-only
// MAP2_S00 outdoor commands in maps/common/characters/air_screamer.c.
// Copyright (C) 2026 shdecompilations
#include <stdlib.h>
#include "air_control.h"
#include "enemy_internal.h"

static void setRate(AirAxis *axis, const AirTracks *tracks, unsigned row)
{
    axis->target = tracks->speeds[row][0];
    axis->acceleration = tracks->speeds[row][1];
}

static void brake(AirAxis *axis, int remaining)
{
    axis->brake = 1;
    axis->remaining = remaining;
}

// sharedFunc_800D5E78. Head follows within 60 degrees of the body.
static void look(AirAxis *neck, int bend, int angle)
{
    int delta = (angle > 682 ? 682 : angle < -682 ? -682 : angle) - bend;
    delta = delta > 5 ? delta-5 : delta < -5 ? delta+5 : 0;
    *neck = (AirAxis){1,6144,delta > 0 ? 1024 : delta < 0 ? -1024 : 0,delta};
}

// sharedFunc_800D569C uses the alternate target for the floor test even
// while facing the primary target. Blend from 4 to 12 metres out.
static int altitude(const AirControl *c, const CombatPoint *target, int distance)
{
    const AirScreamer *a = c->actor;
    int y = target->y;
    int type = collisionFloor(a->target2.x,a->target2.z).type;
    if (distance > 16384 && type != 0 && type != 7 && type != 12) {
        int floor = collisionFloor(a->pos.x,a->pos.z).height;
        int high = (floor < a->floorHeight ? floor : a->floorHeight)-6963;
        if (a->pos.y < high) high = a->pos.y;
        if (distance > 49152) y = high;
        else y += (int)(((int64_t)(high-y)*((distance-16384)>>3))>>12);
    }
    int limit = c->player->pos.y-8192;
    if (limit > -12288) limit = -12288;
    return (y < limit ? limit : y)-a->pos.y;
}

void airSteer(AirControl *c, AirDrive drive, unsigned first, unsigned second)
{
    AirScreamer *a = c->actor;
    AirAxis *axes = c->flight->axis;
    const AirTracks *tracks = c->tracks;
    const CombatPoint *target = drive == StandAdvance || drive == HoverAdvance || drive == GlideAdvance
                              ? &a->target2 : &a->target;
    int angle = enemyAngleDelta(airBearing(&a->pos,target),a->rotation.y);
    int neck = angle/2;
    unsigned clip = a->anim.status/2;
    unsigned forward = 2, vertical = 11, yaw = 30;
    bool turn = true, half = false;
    switch (drive) {
    case StandStill: // 800D5638
    case StandWatch: // 800DF2D0
    case StandStrike: // 800DF80C
    case StandDrop: // 800DF8A0
        turn = false;
        neck = drive == StandWatch ? angle : drive == StandStrike ? angle/4 : 0;
        if (drive == StandDrop && a->anim.status == 2*AirStandFall+1 && a->anim.time > 64*4096) {
            forward = 4;
            yaw = 32;
        }
        break;
    case StandTurn: // 800DF358
        brake(&axes[0],0);
        brake(&axes[1],0);
        half = true;
        break;
    case StandAdvance: { // 800DF448
        int distance = airDistance(&a->pos,target);
        if (clip == AirLaunch) {
            forward = 3;
            vertical = 13;
            yaw = 31;
        } else {
            if (clip == AirTakeOff) vertical = 12;
            int cone = first ? 341 : 682;
            if (distance > a->radius+204 && (unsigned)(angle+cone) < 2u*cone) {
                forward = first ? 3 : 0;
                yaw = first ? 31 : 28;
            }
            brake(&axes[0],distance);
        }
        break;
    }
    case StandPivot: // 800DF60C
    case StandBack: // 800DF710
        if (clip == AirTakeOff) vertical = 12;
        if (drive == StandBack) {
            forward = 1;
            yaw = 29;
        } else brake(&axes[0],0);
        break;
    case HoverAdvance: // 800D57C8
    case HoverFace: // 800D598C
    case HoverBack: { // 800D5B10
        int distance = airDistance(&a->pos,target);
        int dy = altitude(c,target,distance);
        if (drive == HoverBack) forward = 6;
        else {
            bool advance = drive == HoverAdvance;
            forward = advance && distance > a->radius+204 && (unsigned)(angle+512) < 1024 ? 5 : 7;
            brake(&axes[0],advance ? distance : 0);
        }
        yaw = forward+28;
        if (a->anim.status == 2*AirTakeOff+1) vertical = 17;
        else if (clip == AirHoverLoop) vertical = 18;
        else {
            vertical = dy > 204 ? 14 : dy < -204 ? 16 : 15;
            brake(&axes[1],dy);
        }
        break;
    }
    case HoverTurn: // 800D5C90
        forward = 7;
        vertical = 15;
        yaw = 35;
        brake(&axes[0],0);
        brake(&axes[1],0);
        half = true;
        break;
    case HoverStrike: // 800D5D80
    case HoverDrop: // 800D5E14
        forward = 7;
        vertical = drive == HoverStrike ? 20 : 19;
        yaw = 35;
        neck = drive == HoverStrike ? angle/4 : 0;
        turn = false;
        break;
    case HoverDive: // 800E012C
        forward = 5;
        vertical = 19;
        yaw = 33;
        half = true;
        break;
    case GlideAdvance: { // 800E021C
        unsigned sector = abs(angle) <= 512 ? 0 : abs(angle) <= 1536 ? 1 : 2;
        forward = tracks->glide[sector][first&3][second&3];
        yaw = forward+28;
        if (clip == AirLand) {
            forward = 10;
            vertical = 25;
        } else if (clip == AirLaunch) vertical = 24;
        else {
            int dy = altitude(c,target,airDistance(&a->pos,target));
            vertical = dy > 204 ? 21 : dy < -204 ? 23 : 22;
            brake(&axes[1],dy);
        }
        break;
    }
    case GlideStrike: // 800E041C
    case GlideDrop: // 800E04B0
        forward = 9;
        vertical = drive == GlideStrike ? 27 : 26;
        yaw = 37;
        neck = drive == GlideStrike ? angle/4 : 0;
        turn = false;
        break;
    case GlideTurn: // 800E0514
        forward = 9;
        vertical = 22;
        yaw = 37;
        half = true;
        brake(&axes[1],target->y-a->pos.y);
        break;
    }
    setRate(&axes[0],tracks,forward);
    setRate(&axes[1],tracks,vertical);
    setRate(&axes[3],tracks,yaw);
    if (drive == HoverDive) axes[0].target /= 2;
    if (turn) {
        brake(&axes[3],angle);
        if (half) axes[3].target /= 2;
        if (angle < -5) {
            axes[3].target = -axes[3].target;
            axes[3].acceleration = -axes[3].acceleration;
        } else if (angle <= 5) axes[3].target = axes[3].acceleration = 0;
    } else axes[3].target = 0;
    look(&axes[5],a->bend,neck);
}
