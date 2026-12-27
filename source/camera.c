// SPDX-License-Identifier: GPL-3.0-only
// Adapted from vcSetNearRoadAryByCharaPos, vcGetBestNewCurNearRoad,
// vcSetCurNearRoadInVC_WORK, vcMakeIdealCamPosUseVC_ROAD_DATA,
// vcMakeIdealCamPosForFixAngCam, vcMakeNormalWatchTgtPos,
// vcMakeIdealCamPosForThroughDoorCam and vcRetThroughDoorCamEndF,
// vcAutoRenewalCamTgtPos, vcFlipFromCamExclusionArea, vcRenewalCamData,
// vcReturnPreAutoCamWork,
// vcRetSelfViewEffectRate and vcMixSelfViewEffectToWatchTgtPos.
// Copyright (C) 2026 shdecompilations
#include "camera.h"
#include "fixed_angle.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#ifdef ARM9
#include <nds.h>
#else
#include <math.h>
#endif

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Camera road data requires a little-endian target
#endif
_Static_assert(sizeof(CameraRoad) == 24, "USA camera road layout");

enum { RoadNormal, RoadEffect, RoadEvent, RoadTypes };
enum { RoadWarpIn = 2, RoadWarpOut = 4, RoadNoExclusion = 8, RoadLimitHighWatch = 16 };
enum { RoadNoEnemy = 32, RoadNearEnemy = 64, RoadMerge = 128 };
enum { NearRadius = 20*4096 };

bool cameraLoadRoads(FILE *file, unsigned map, CameraRoads *out)
{
    char magic[4];
    uint16_t version, count;
    out->count = 0;
    if (map >= MapOverlayCount || fread(magic, 1, 4, file) != 4 || memcmp(magic, "SHCR", 4) ||
        fread(&version, 2, 1, file) != 1 || version != 1 ||
        fread(&count, 2, 1, file) != 1 || !count || count > MapOverlayCount)
        return false;
    for (unsigned i = 0; i < count; i++) {
        uint16_t entry[2];
        if (fread(entry, 2, 2, file) != 2 || entry[0] >= MapOverlayCount ||
            entry[1] > CameraMaxRoads) return false;
        if (entry[0] == map && entry[1]) {
            if (fread(out->roads, sizeof out->roads[0], entry[1], file) != entry[1]) return false;
            out->count = entry[1];
            return true;
        }
        if (fseek(file, entry[1] * (long)sizeof out->roads[0], SEEK_CUR)) return false;
    }
    return false;
}

static bool nearby(const CameraArea *area, int x, int z)
{
    return x+NearRadius >= area->minX*256 && x-NearRadius <= area->maxX*256 &&
           z+NearRadius >= area->minZ*256 && z-NearRadius <= area->maxZ*256;
}

static int edgeDistance(int min, int max, int coordinate)
{
    if (coordinate > max) return coordinate-max;
    if (coordinate < min) return min-coordinate;
    int fromMin = min-coordinate, fromMax = coordinate-max;
    return fromMin > fromMax ? fromMin : fromMax;
}

static int areaDistance(const CameraArea *area, int x, int z, bool canBeNegative)
{
    int dx = edgeDistance(area->minX*256, area->maxX*256, x);
    int dz = edgeDistance(area->minZ*256, area->maxZ*256, z);
    if (dx >= 0) return dx+(dz >= 0 ? dz : 0);
    if (dz >= 0) return dz;
    if (!canBeNegative) return 0;
    return dx > dz ? dx : dz;
}

static unsigned roadType(const CameraRoad *road) { return road->type >> 2 & 7; }

int cameraSelectRoad(const CameraRoads *map, int old, int x, int z, int heading, bool nearEnemy)
{
    const unsigned disabled = nearEnemy ? RoadNoEnemy : RoadNearEnemy;
    const unsigned searchOrder[] = {RoadEvent, RoadNormal, RoadEffect};
    int nearest[RoadTypes] = {CameraNoRoad, CameraNoRoad, CameraNoRoad};
    int distance[RoadTypes] = {INT_MAX, INT_MAX, INT_MAX};
    int oldDistance = INT_MAX;
    for (unsigned i = 0; i < map->count; i++) {
        const CameraRoad *road = &map->roads[i];
        if ((road->flags & disabled) ||
            !(nearby(&road->switching, x, z) || nearby(&road->movement, x, z)))
            continue;
        unsigned type = roadType(road);
        if (type >= RoadTypes) continue;
        int dist = areaDistance(&road->switching, x, z, road->flags & RoadMerge);
        if (dist <= distance[type]) {
            distance[type] = dist;
            nearest[type] = i;
        }
        if (i == (unsigned)old) oldDistance = dist;
    }

    int next = CameraNoRoad, nextDistance = INT_MAX;
    unsigned nextPriority = RoadNormal;
    for (unsigned i = 0; i < RoadTypes; i++) {
        unsigned type = searchOrder[i];
        int dist = distance[type];
        if (nearest[type] == CameraNoRoad) continue;
        if ((type > nextPriority && dist <= 0) ||
            (dist < nextDistance && (type >= nextPriority || nextDistance > 0))) {
            next = nearest[type];
            nextDistance = dist;
            nextPriority = type;
        }
    }

    if (oldDistance == INT_MAX || old == next) return next;
    const CameraRoad *prior = &map->roads[old];
    unsigned oldPriority = roadType(prior);
    int advantage = oldPriority == RoadEvent ? 614 : 1433;
    if (nextPriority < oldPriority && oldDistance < advantage*2) return old;
    if (oldPriority < nextPriority && nextDistance <= 0) return next;
    if (nextDistance >= oldDistance-advantage) return old;
    const CameraArea *area = &prior->movement;
    int axis = area->maxZ-area->minZ < area->maxX-area->minX ? 1024 : 0;
    int angle = (heading-axis) & 2047;
    if (angle > 1024) angle = 2048-angle;
    return oldDistance < 0 && angle < 227 ? old : next;
}

static unsigned lengthXZ(int x, int z)
{
    unsigned greatest = abs(x) > abs(z) ? abs(x) : abs(z);
    unsigned shift = greatest > 32767 ? 17-__builtin_clz(greatest) : 0;
    x >>= shift;
    z >>= shift;
    unsigned squared = x*x+z*z;
#ifdef ARM9
    return sqrt32(squared) << shift;
#else
    return (unsigned)sqrt(squared) << shift;
#endif
}

static int clamp(int value, int min, int max)
{
    return value < min ? min : value > max ? max : value;
}

static int multiply(int a, int b)
{
    return (int)((int64_t)a*b >> 12);
}

static int normalizeAngle(int angle)
{
    return ((angle+2048)&4095)-2048;
}

static int direction(int x, int z)
{
#ifdef ARM9
    return normalizeAngle(fixedAngle(x, z));
#else
    return normalizeAngle(lround(atan2(x, z)*(2048.0/3.141592653589793)));
#endif
}

static int angleSin(int angle)
{
#ifdef ARM9
    return sinLerp(angle*8);
#else
    return lround(sin(angle*(3.141592653589793/2048.0))*4096);
#endif
}

static CameraVector offsetHeading(CameraVector origin, int angle, int distance)
{
    origin.x += multiply(distance, angleSin(angle));
    origin.z += multiply(distance, angleSin(angle+1024));
    return origin;
}

// vwRet3DLength scales in four-bit steps before taking the root.
static int roadLength(int x, int y, int z)
{
    int magnitude = abs(x);
    if (abs(y) > magnitude) magnitude = abs(y);
    if (abs(z) > magnitude) magnitude = abs(z);
    int shift = magnitude < 4*4096 ? 0 : magnitude < 64*4096 ? 4 : magnitude < 1024*4096 ? 8 : 12;
    x >>= shift;
    y >>= shift;
    z >>= shift;
    unsigned squared = x*x+y*y+z*z;
#ifdef ARM9
    return sqrt32(squared) << shift;
#else
    return (int)sqrt(squared) << shift;
#endif
}

static int insetAxis(int coordinate, int min, int max)
{
    if (max-min < 32) return (min+max)*128;
    return clamp(coordinate, min*256+4096, max*256-4096);
}

static CameraVector stayInRoad(CameraVector position, const CameraArea *bounds)
{
    position.x = insetAxis(position.x, bounds->minX, bounds->maxX);
    position.z = insetAxis(position.z, bounds->minZ, bounds->maxZ);
    return position;
}

static CameraVector idealRoadEye(CameraMotion *motion, const CameraRoad *road, const CameraSubject *subject)
{
    static const int defaultDistance[] = {7372, 8192, 10240, 10240};
    static const int blendMin[] = {179, 179, 512, 512};
    static const int blendMax[] = {512, 768, 1280, 1280};
    unsigned size = road->type & 3;
    int behind = subject->heading+2048;
    int angle = normalizeAngle(motion->idealHeading-behind);
    if (abs(subject->angularSpeed) > 227) angle = clamp(angle, -136, 136);
    else angle = angle < 0 ? -136 : 136;
    motion->idealHeading = normalizeAngle(behind+angle);

    CameraVector actor = subject->position;
    CameraVector nearest = stayInRoad(actor, &road->movement);
    int rise = abs(motion->eye.y-actor.y)-6144;
    int distance = roadLength(nearest.x-actor.x, rise > 0 ? rise : 0, nearest.z-actor.z) >> 4;
    int reach = defaultDistance[size];
    if (distance > blendMax[size]) reach = 1638;
    else if (distance > blendMin[size])
        reach += (1638-reach)*(distance-blendMin[size])/(blendMax[size]-blendMin[size]);

    CameraVector ideal = offsetHeading(actor, motion->idealHeading, reach);
    ideal.y = clamp(subject->topY-1638, road->minY*256, road->maxY*256);
    return stayInRoad(ideal, &road->movement);
}

static CameraVector idealFixedEye(CameraVector eye, const CameraRoad *road, const CameraSubject *subject)
{
    const CameraArea *bounds = &road->movement;
    CameraVector actor = subject->position;
    int dx = edgeDistance(bounds->minX*256, bounds->maxX*256, actor.x);
    int dz = edgeDistance(bounds->minZ*256, bounds->maxZ*256, actor.z);
    int outsideX = dx > 0 ? dx : 0, outsideZ = dz > 0 ? dz : 0;
    int setback = 6144+(outsideX > outsideZ ? outsideX : outsideZ)/2;
    int distance = roadLength(actor.x-eye.x, 0, actor.z-eye.z);
    int forwardRatio = (7*4096-clamp(distance, 6144, 7*4096))*4096/22528;
    int forward = multiply(forwardRatio, 2867);
    CameraVector ideal = offsetHeading(actor, subject->heading, forward);
    ideal = offsetHeading(ideal, road->yaw*16+2048, setback);
    return stayInRoad(ideal, bounds);
}

static CameraVector limitTargetStep(CameraVector current, CameraVector target, int limit)
{
    int dx = target.x-current.x, dz = target.z-current.z;
    if (roadLength(dx, 0, dz) > limit) {
        CameraVector limited = offsetHeading(current, direction(dx, dz), limit);
        limited.y = target.y;
        return limited;
    }
    return target;
}

static int maxTargetStep(const CameraSubject *subject, int dt)
{
    return multiply(clamp(subject->speed+4096+abs(subject->angularSpeed)*8, 9011, 6*4096), dt);
}

static const CameraArea *exclusionBounds(const CameraRoads *map, const CameraRoad *road,
                                         const CameraSubject *subject, CameraVector target)
{
    const CameraArea *bounds = &road->movement;
    if (!(road->flags & RoadMerge)) return bounds;

    int nearest = 0;
    int x = subject->position.x, z = subject->position.z;
    unsigned disabled = subject->nearEnemy ? RoadNoEnemy : RoadNearEnemy;
    for (unsigned i = 0; i < map->count; i++) {
        const CameraRoad *candidate = &map->roads[i];
        if (roadType(candidate) != roadType(road) || !(candidate->flags & RoadMerge) ||
            (candidate->flags & disabled) ||
            !(nearby(&candidate->switching, x, z) || nearby(&candidate->movement, x, z)))
            continue;
        int distance = areaDistance(&candidate->movement, target.x, target.z, true);
        if (distance <= nearest) {
            nearest = distance;
            bounds = &candidate->movement;
        }
    }
    return bounds;
}

static CameraVector excludeActor(CameraMotion *motion, const CameraRoads *map, const CameraRoad *road,
                                 const CameraSubject *subject, CameraVector target, int dt)
{
    static const int radii[] = {16384, 16384, 15155, 13107, 11059, 9420, 7782, 6144, 5324};
    int dx = target.x-subject->position.x, dz = target.z-subject->position.z;
    int angle = direction(dx, dz);
    unsigned relative = abs(normalizeAngle(angle-subject->heading));
    unsigned interval = relative/256;
    int radius = radii[interval];
    if (interval < 8)
        radius += (radii[interval+1]-radius)*(int)(relative%256)/256;
    unsigned size = road->type & 3;
    if (size == 0 || size == 3) radius = multiply(radius, 2867);
    int minimum = motion->exclusionRadius+multiply(dt, -2048);
    if (motion->exclusionRadius >= 0 && radius < minimum) radius = minimum;
    motion->exclusionRadius = radius;
    int overlap = radius-roadLength(dx, 0, dz);
    if (overlap <= 0) return target;
    CameraVector adjusted = offsetHeading(target, angle, overlap);
    return stayInRoad(adjusted, exclusionBounds(map, road, subject, target));
}

static int roadTargetY(const CameraRoad *road, CameraVector current, const CameraSubject *subject, int y)
{
    int distance = roadLength(subject->position.x-current.x, 0, subject->position.z-current.z);
    int minimum = road->minY*256, maximum = road->maxY*256;
    switch (road->type >> 5) {
    case 1:
    case 2: {
        int nearRatio = multiply(7*4096-clamp(distance, 4915, 7*4096), 706);
        if ((road->type >> 5) == 2) nearRatio = 4096-nearRatio;
        return multiply(minimum, nearRatio)+multiply(maximum, 4096-nearRatio);
    }
    case 3:
        return clamp(y, minimum, maximum);
    default: {
        int range = distance > 1228 ? (distance-1228)/4 : 0;
        return clamp(y, subject->topY-1024-range, subject->topY-1024+range);
    }
    }
}

static bool updateRoad(CameraMotion *motion, const CameraRoads *map, int index,
                       const CameraSubject *subject, int dt, bool farWatch, bool warp)
{
    if ((unsigned)index >= map->count || cameraRoadMode(&map->roads[index]) > CameraFixedAngle) {
        motion->active = false;
        return false;
    }
    const CameraRoad *road = &map->roads[index];
    bool initial = !motion->active;
    warp = warp || initial || (motion->road != road &&
        ((road->flags & RoadWarpIn) || (motion->road->flags & RoadWarpOut)));
    if (initial) {
        motion->eye = subject->position;
        motion->idealHeading = normalizeAngle(subject->heading+2048);
    }
    motion->road = road;
    motion->active = true;
    bool fixed = cameraRoadMode(road) == CameraFixedAngle;
    CameraVector ideal = fixed ? idealFixedEye(motion->eye, road, subject) : idealRoadEye(motion, road, subject);
    bool warpTarget = warp || (farWatch && !fixed);
    if (warpTarget) {
        motion->target = ideal;
        motion->exclusionRadius = -1;
    }
    int limit = maxTargetStep(subject, dt);
    CameraVector target = limitTargetStep(motion->target, ideal, limit);
    if (cameraRoadMode(road) == CameraChase && !(road->flags & RoadNoExclusion)) {
        target = excludeActor(motion, map, road, subject, target, dt);
        target = limitTargetStep(motion->target, target, limit);
    }
    target.y = roadTargetY(road, motion->target, subject, dt || warpTarget ? ideal.y : motion->target.y);
    motion->target = target;
    if (warp) {
        motion->eye = target;
        motion->velocity = (CameraVector){0};
        motion->aim.active = false;
    } else {
        cameraAdvanceEye(motion, dt);
    }
    return true;
}

bool cameraTickRoad(CameraMotion *motion, const CameraRoads *map, int index,
                    const CameraSubject *subject, int dt, bool farWatch)
{
    return updateRoad(motion, map, index, subject, dt, farWatch, false);
}

bool cameraWarpRoadFromScene(CameraMotion *motion, const CameraRoads *map, int index,
                             const CameraSubject *subject, CameraVector eye, int previousHeading, int dt)
{
    if ((unsigned)index >= map->count) return false;
    // vcReturnPreAutoCamWork sets the warp flags and retains the scene eye
    // and the last automatic heading for the first chase calculation.
    *motion = (CameraMotion){.eye = eye, .road = &map->roads[index],
                             .idealHeading = previousHeading, .active = true};
    return updateRoad(motion, map, index, subject, dt, false, true);
}

// vwRetNewVelocityToTargetVal also governs the look angles after the target
// rotation has been converted to the shortest signed angular difference.
static int approachSpeed(int speed, int delta, int acceleration, int maximum, int brake, int dt)
{
    int change = multiply(acceleration, dt);
    speed = clamp(speed+(delta < 0 ? -change : change), -maximum, maximum);
    int limit = multiply(brake, abs(delta));
    if (delta < 0 && speed < -limit) return -limit;
    if (delta >= 0 && speed > limit) return limit;
    return speed;
}

int cameraEventProjection(int rate)
{
    // Screen_CutsceneCameraStateUpdate interpolates the PS1 projection
    // with the same shade that moves the lower framing bound.
    return 224 + (153*clamp(rate, 0, 4095) >> 12);
}

// vcMakeNewBaseCamAng. On VC_MV_SETTLE roads the two fixed-angle
// bytes are the endpoints of a yaw arc. They can straddle zero.
typedef struct { int m[3][3]; } Rotation;

static Rotation rotation(int pitch, int yaw, int roll)
{
    int sx = angleSin(pitch), cx = angleSin(pitch+1024);
    int sy = angleSin(yaw), cy = angleSin(yaw+1024);
    int ss = multiply(sy,sx), cs = multiply(cy,sx);
    if (!roll) return (Rotation){{
        {cy, ss, multiply(sy,cx)}, {0, cx, -sx}, {-sy, cs, multiply(cy,cx)}
    }};
    int sz = angleSin(roll), cz = angleSin(roll+1024);
    return (Rotation){{
        {(cy*cz+ss*sz)>>12, (ss*cz-cy*sz)>>12, multiply(sy,cx)},
        {multiply(cx,sz), multiply(cx,cz), -sx},
        {(cs*sz-sy*cz)>>12, (sy*sz+cs*cz)>>12, multiply(cy,cx)}
    }};
}

static Rotation product(const Rotation *a, const Rotation *b, bool transpose)
{
    Rotation result;
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) {
        int sum = 0;
        for (int k=0; k<3; k++) sum += (transpose ? a->m[k][i] : a->m[i][k])*b->m[k][j];
        result.m[i][j] = sum>>12;
    }
    return result;
}

static CameraVector relativeVector(const Rotation *base, int x, int y, int z)
{
    x >>= 4;
    y >>= 4;
    z >>= 4;
    if (!base) return (CameraVector){x,y,z};
    const int (*m)[3] = base->m;
    return (CameraVector){(m[0][0]*x+m[1][0]*y+m[2][0]*z)>>12,
                          (m[0][1]*x+m[1][1]*y+m[2][1]*z)>>12,
                          (m[0][2]*x+m[1][2]*y+m[2][2]*z)>>12};
}

// Preserve the current view while changing its reference frame.
// vcRenewalBaseCamAngAndAdjustOfsCamAng and vwMatrixToAngleYXZ.
static void changeBase(CameraAim *aim, const Rotation *base)
{
    Rotation old = rotation(aim->basePitch,aim->baseYaw,0);
    Rotation offset = rotation(aim->pitch,aim->yaw,aim->roll);
    Rotation change = product(base,&old,true);
    Rotation adjusted = product(&change,&offset,false);
    const int (*r)[3] = adjusted.m;
    aim->pitch = direction(-r[1][2], lengthXZ(r[0][2],r[2][2]));
    if (abs(aim->pitch) == 1024) {
        int sign = aim->pitch > 0 ? 1 : -1;
        aim->yaw = direction(sign*r[0][1],sign*r[2][1]);
        aim->roll = 0;
    } else {
        aim->yaw = direction(r[0][2],r[2][2]);
        aim->roll = direction(r[1][0],r[1][1]);
    }
}

static bool updateBase(CameraAim *aim, const CameraRoad *road, CameraVector watch,
                       int speed, int dt, Rotation *base)
{
    int pitch = 0, yaw = 0;
    if (road && cameraRoadMode(road) == CameraSettle) {
        int angle = direction(-watch.y,roadLength(watch.x,0,watch.z));
        int heading = direction(watch.x,watch.z);
        int start = road->pitch*16, end = road->yaw*16;
        int a = normalizeAngle(heading-start), b = normalizeAngle(heading-end);
        yaw = a >= 0 && b <= 0 ? heading : abs(a) < abs(b) ? start : end;
        if (aim->active) {
            int limit = speed && abs(angle) < 853 ? multiply(dt,1365) : 0;
            yaw = aim->baseYaw + clamp(normalizeAngle(yaw-aim->baseYaw),-limit,limit);
        }
        yaw = normalizeAngle(yaw);

        // vwOresenHokan interpolates 0, 15, 60, 110, 110 degrees
        // over a quarter turn before clamping the result to 90 degrees.
        static const int knots[] = {0,170,682,1251,1251};
        int i = abs(angle)>>8, t = abs(angle)&255;
        pitch = i >= 4 ? 1024 : (knots[i]*(256-t)+knots[i+1]*t)>>8;
        if (pitch > 1024) pitch = 1024;
        if (angle < 0) pitch = -pitch;
    }
    if (!(pitch || yaw || aim->basePitch || aim->baseYaw)) return false;
    *base = rotation(pitch,yaw,0);
    if (aim->active && (pitch != aim->basePitch || yaw != aim->baseYaw)) changeBase(aim,base);
    aim->basePitch = pitch;
    aim->baseYaw = yaw;
    return pitch || yaw;
}

static bool trackAim(CameraAim *aim, const CameraRoad *road, CameraPose wanted, const CameraSubject *subject,
                     bool frameActor, CameraHeadWatch head, int projection, unsigned speedShift, int maxYawSpeed, int dt)
{
    Rotation rotationBase;
    int x = wanted.watchX-wanted.x, y = wanted.watchY-wanted.y, z = wanted.watchZ-wanted.z;
    CameraVector watch = relativeVector(NULL,x,y,z);
    const Rotation *base = updateBase(aim,road,watch,subject->speed,dt,&rotationBase) ? &rotationBase : NULL;
    if (base) watch = relativeVector(base,x,y,z);
    int pitch = direction(-watch.y,lengthXZ(watch.x,watch.z));
    int yaw = direction(watch.x,watch.z);
    if (frameActor) {
        // USA 1.1 gameplay screen angles at projection 224.
        int horizontal = 313, vertical = 256;
        if (projection != 224) {
            horizontal = direction(320, projection)/2;
            vertical = direction(224, projection)/2;
        }
        // vcMakeOfsCam2CharaBottomAndTopAngByBaseMatT. Both
        // endpoints must be expressed in the same frame as the watch.
        int dx = subject->position.x-wanted.x, dz = subject->position.z-wanted.z;
        CameraVector feet = relativeVector(base,dx,subject->position.y-wanted.y,dz);
        CameraVector headPos = relativeVector(base,dx,subject->topY-wanted.y,dz);
        int actorYaw = normalizeAngle(direction(headPos.x,headPos.z)-yaw);
        yaw += actorYaw-clamp(actorYaw, -horizontal, horizontal);
        int bottom = normalizeAngle(direction(-feet.y,lengthXZ(feet.x,feet.z))-pitch);
        int top = normalizeAngle(direction(-headPos.y,lengthXZ(headPos.x,headPos.z))-pitch);
        int adjust = bottom < -vertical ? bottom+vertical : 0;
        if (top-adjust > vertical) adjust = top-vertical;
        pitch += clamp(adjust, -341, 341);
    }
    if (!aim->active) {
        *aim = (CameraAim){.pitch = normalizeAngle(pitch), .yaw = normalizeAngle(yaw),
                           .roll = head.roll, .active = true,
                           .basePitch=aim->basePitch, .baseYaw=aim->baseYaw};
        return true;
    }
    int pitchAcceleration = 4915+multiply(1966, head.weight);
    int yawAcceleration = 9011+multiply(3605, head.weight)+clamp(subject->speed, 0, 8192);
    int pitchLimit = (901+multiply(901, head.weight)) >> speedShift;
    int yawLimit = (2867+multiply(2867, head.weight)) >> speedShift;
    if (maxYawSpeed) yawLimit = maxYawSpeed >> speedShift;
    aim->pitchSpeed = approachSpeed(aim->pitchSpeed, normalizeAngle(pitch-aim->pitch),
                                    pitchAcceleration, pitchLimit, 8*pitchAcceleration, dt);
    aim->yawSpeed = approachSpeed(aim->yawSpeed, normalizeAngle(yaw-aim->yaw),
                                  yawAcceleration, yawLimit, 3*yawAcceleration, dt);
    aim->rollSpeed = approachSpeed(aim->rollSpeed, normalizeAngle(head.roll-aim->roll), 1638, 1638, 12288, dt);
    aim->pitch = normalizeAngle(aim->pitch+multiply(aim->pitchSpeed, dt));
    aim->yaw = normalizeAngle(aim->yaw+multiply(aim->yawSpeed, dt));
    aim->roll = normalizeAngle(aim->roll+multiply(aim->rollSpeed, dt));
    // At 30 Hz the braked speed can round to zero within four angle units.
    return abs(normalizeAngle(pitch-aim->pitch)) <= 4 && abs(normalizeAngle(yaw-aim->yaw)) <= 4;
}

void cameraTrackRoadAim(CameraMotion *motion, CameraPose wanted, const CameraSubject *subject,
                        bool frameActor, int projection, int dt)
{
    trackAim(&motion->aim, motion->road, wanted, subject, frameActor, (CameraHeadWatch){0}, projection, 0, 0, dt);
}

bool cameraTrackAim(CameraAim *aim, CameraPose wanted, const CameraSubject *subject,
                    bool frameActor, int dt)
{
    return trackAim(aim, NULL, wanted, subject, frameActor, (CameraHeadWatch){0}, 224, 0, 0, dt);
}

void cameraResumeFromScene(CameraMotion *motion, const CameraRoad *road,
                           const CameraSubject *subject, CameraPose view, CameraVector target)
{
    CameraVector eye = {view.x, view.y, view.z};
    *motion = (CameraMotion){.target = target, .eye = eye, .road = road, .active = true,
                             .idealHeading = subject->heading+2048, .exclusionRadius = -1};
    cameraTrackAim(&motion->aim, view, subject, false, 0);
}

void cameraTrackDoorAim(CameraAim *aim, CameraPose wanted, const CameraSubject *subject,
                        CameraHeadWatch headWatch, int dt)
{
    trackAim(aim, NULL, wanted, subject, false, headWatch, 224, 0, 0, dt);
}

int cameraDoorHeadWeight(CameraVector eye, const CameraHead *head, const CameraFocus *focus)
{
    // vcRetSelfViewEffectRate derives the blend from the eye before it moves.
    int distance = roadLength((eye.x-head->position.x)>>4, (eye.y-head->position.y)>>4,
                              (eye.z-head->position.z)>>4);
    int weight = 1433*(307-clamp(distance,128,307))/179;
    if (focus) weight = multiply(weight, clamp((focus->distance-8192)/2,0,4096));
    return weight;
}

CameraHeadWatch cameraBlendHead(CameraPose *watch, const CameraHead *head, int weight, bool nearEnemy)
{
    if (!weight) return (CameraHeadWatch){0};
    const int16_t (*r)[3] = head->rotation;
    int pitch = direction(-r[1][2], lengthXZ(r[0][2],r[2][2]));
    int yaw = direction(r[0][2],r[2][2]);
    int roll = direction(r[1][0],r[1][1]);
    if (abs(pitch) == 1024) {
        int sign = pitch < 0 ? -1 : 1;
        yaw = direction(sign*r[0][1],sign*r[2][1]);
        roll = 0;
    }
    int headTurn = normalizeAngle(yaw-head->heading);
    int dx = watch->watchX-watch->x, dy = watch->watchY-watch->y, dz = watch->watchZ-watch->z;
    int levelPitch = clamp(direction(-dy, roadLength(dx,0,dz)), -796, 796);
    if (head->motion != CameraHeadRun && head->motion != CameraHeadLook) roll >>= 1;
    switch (head->motion) {
    case CameraHeadIdle: {
        int turn = abs(headTurn);
        if (turn > 45) turn = 45+((turn-45)>>3);
        yaw = head->heading+(headTurn < 0 ? -turn : turn);
        pitch += (levelPitch>>1)-91;
        break;
    }
    case CameraHeadTurn: {
        int sector = (head->heading>>7)&15;
        pitch -= 68+(sector == 0 || sector == 5 ? 11 : 0);
    }
    // A turn uses the same damped heading correction as a stride.
    /* fall through */
    case CameraHeadWalk:
    case CameraHeadRun:
        yaw = head->heading+clamp(headTurn>>3,-113,113);
        pitch += levelPitch>>1;
        break;
    case CameraHeadLook:
        yaw = nearEnemy ? head->heading : yaw+341;
        pitch = (nearEnemy ? -79 : pitch-91)+(levelPitch>>1);
        if (nearEnemy) roll = 0;
        break;
    default:
        if (head->motion != CameraHeadFall) yaw = head->heading;
        pitch = multiply(levelPitch,2867);
        break;
    }
    pitch = clamp(pitch,-910,910);
    int distance = roadLength(dx,dy,dz), cosine = angleSin(pitch+1024);
    int newX = multiply(cosine, multiply(distance,angleSin(yaw)));
    int newY = -multiply(distance,angleSin(pitch));
    int newZ = multiply(cosine, multiply(distance,angleSin(yaw+1024)));
    watch->watchX += multiply(newX-dx,weight);
    watch->watchY += multiply(newY-dy,weight);
    watch->watchZ += multiply(newZ-dz,weight);
    return (CameraHeadWatch){weight, multiply(roll,weight)};
}

// vcMakeCamMatAndCamAngByBaseAngAndOfsAng. Column 2 looks forward.
// PS1 down is column 1. The DSi view reverses both world Y and Z.
CameraPose cameraOrientedView(CameraVector eye, const CameraAim *aim, CameraVector *up)
{
    Rotation view = rotation(aim->pitch,aim->yaw,aim->roll);
    if (aim->basePitch || aim->baseYaw) {
        Rotation base = rotation(aim->basePitch,aim->baseYaw,0);
        view = product(&base,&view,false);
    }
    if (up) *up = (CameraVector){-view.m[0][1],view.m[1][1],view.m[2][1]};
    return (CameraPose){eye.x,eye.y,eye.z,eye.x+view.m[0][2],eye.y+view.m[1][2],eye.z+view.m[2][2]};
}

CameraPose cameraAimView(CameraVector eye, const CameraAim *aim)
{
    return cameraOrientedView(eye,aim,NULL);
}

CameraPose cameraInitialView(const CameraSubject *subject)
{
    // vcSetCameraUseWarp starts a level view 1.5 metres behind Harry.
    CameraVector eye = subject->position;
    eye.y -= 6963;
    eye = offsetHeading(eye, subject->heading, -6144);
    CameraAim aim = {.yaw = subject->heading};
    return cameraAimView(eye, &aim);
}

static CameraPose followWatch(const CameraRoad *road, CameraVector eye, int x, int z, int bottomY,
                              int headingSin, int headingCos, bool extend)
{
    int watchRadius = (road->type & 3) < 2 ? 4096 : 10240;
    int reach = watchRadius == 4096 ? 4*4096 : 8*4096;
    int dx = x-eye.x, dz = z-eye.z;
    int distance = lengthXZ(dx, dz);
    int watchX = x+(watchRadius*headingSin >> 12);
    int watchZ = z+(watchRadius*headingCos >> 12);
    if (extend && distance && distance < reach) {
        watchX += dx*(reach-distance)/distance;
        watchZ += dz*(reach-distance)/distance;
    }
    return (CameraPose){eye.x, eye.y, eye.z, watchX, bottomY+road->watchY*256, watchZ};
}

CameraPose cameraRoadWatch(const CameraRoad *road, CameraVector eye, int x, int z, int bottomY,
                           int headingSin, int headingCos)
{
    if (cameraRoadMode(road) != CameraFixedAngle)
        return followWatch(road, eye, x, z, bottomY, headingSin, headingCos, cameraRoadMode(road) == CameraChase);
    int pitch = road->pitch*16, yaw = road->yaw*16;
    int horizontal = multiply(1024, angleSin(pitch+1024));
    return (CameraPose){eye.x, eye.y, eye.z,
                        eye.x+16*multiply(horizontal, angleSin(yaw)),
                        eye.y+16*multiply(-1024, angleSin(pitch)),
                        eye.z+16*multiply(horizontal, angleSin(yaw+1024))};
}

void cameraLimitRoadWatch(const CameraRoad *road, CameraPose *view, int projection)
{
    if (!(road->flags & RoadLimitHighWatch) || cameraRoadMode(road) != CameraChase) return;
    // vcAdjustWatchYLimitHighWhenFarView accounts for the top of the PS1 viewport.
    int halfHeightAngle = projection == 224 ? 302 : direction(112, projection);
    int maximumPitch = direction(view->y+5*4096, 13*4096)-halfHeightAngle;
    int distance = roadLength(view->watchX-view->x, 0, view->watchZ-view->z);
    int pitch = direction(view->y-view->watchY, distance);
    if (pitch > maximumPitch && maximumPitch > -1024)
        view->watchY = view->y-16*((distance>>4)*angleSin(maximumPitch)/angleSin(maximumPitch+1024));
}

// vwRenewalXZVelocityToTargetPos accelerates along the camera ray,
// limits the forward speed near the target, and damps lateral velocity.
void cameraAdvanceEyeWithParams(CameraMotion *motion, int dt, const CameraMoveParams *params)
{
    CameraVector *eye = &motion->eye, *velocity = &motion->velocity;
    int dx = motion->target.x-eye->x, dz = motion->target.z-eye->z;
    int dy = motion->target.y-eye->y;
    if (!(dx | dy | dz | velocity->x | velocity->y | velocity->z)) return;
    int distance = lengthXZ(dx, dz);
    int sx = distance ? (int)((int64_t)dx*4096/distance) : 0;
    int cz = distance ? (int)((int64_t)dz*4096/distance) : 4096;
    int acceleration = multiply(dt, params->accelXZ);
    velocity->x += multiply(acceleration, sx);
    velocity->z += multiply(acceleration, cz);
    int speed = lengthXZ(velocity->x, velocity->z);
    if (speed > params->maxXZ) {
        velocity->x = velocity->x*params->maxXZ/speed;
        velocity->z = velocity->z*params->maxXZ/speed;
    }
    int forwardLimit = distance > 409 ? multiply(distance-409, params->accelXZ*2/5) : 0;
    int forward = multiply(velocity->x, sx)+multiply(velocity->z, cz);
    if (forward > forwardLimit) {
        velocity->x -= multiply(forward-forwardLimit, sx);
        velocity->z -= multiply(forward-forwardLimit, cz);
    }
    int lateral = multiply(velocity->x, cz)-multiply(velocity->z, sx);
    int change = clamp(lateral, -(forwardLimit/2), forwardLimit/2);
    change -= clamp(change, -12*dt, 12*dt);
    velocity->x += multiply(change-lateral, cz);
    velocity->z -= multiply(change-lateral, sx);

    velocity->y = approachSpeed(velocity->y, dy, params->accelY, params->maxY, params->accelY, dt);
    eye->x += multiply(velocity->x, dt);
    eye->y += multiply(velocity->y, dt);
    eye->z += multiply(velocity->z, dt);
}

static const CameraMoveParams defaultMove = {10*4096, 3*4096, 6*4096, 2*4096};

void cameraAdvanceEye(CameraMotion *motion, int dt)
{
    cameraAdvanceEyeWithParams(motion, dt, &defaultMove);
}

void cameraTickScenePose(CameraMotion *motion, const CameraSubject *subject,
                         const CameraOverride *scene, unsigned speedShift, int dt)
{
    CameraPose wanted = scene->target;
    motion->target = (CameraVector){wanted.x, wanted.y, wanted.z};
    if (scene->warpEye || !motion->active) {
        motion->eye = motion->target;
        motion->velocity = (CameraVector){0};
    } else {
        CameraMoveParams move = defaultMove;
        move.maxXZ >>= speedShift;
        move.maxY >>= speedShift;
        cameraAdvanceEyeWithParams(motion, dt, &move);
    }
    wanted.x = motion->eye.x;
    wanted.y = motion->eye.y;
    wanted.z = motion->eye.z;
    if (scene->warpWatch || !motion->active) motion->aim.active = false;
    trackAim(&motion->aim, NULL, wanted, subject, false, (CameraHeadWatch){0}, 224, speedShift, scene->maxYawSpeed, dt);
    motion->active = true;
}

bool cameraFocusEnemy(CameraVector actor, CameraVector enemy, int watchY, CameraFocus *focus)
{
    const int maxDistance = 15*4096;
    int dx = enemy.x-actor.x, dz = enemy.z-actor.z;
    if (abs(dx) >= maxDistance || abs(dz) >= maxDistance) return false;
    int distance = roadLength(dx, 0, dz);
    if (distance >= maxDistance) return false;
    *focus = (CameraFocus){distance, watchY};
    return true;
}

static CameraVector farWatchTarget(const CameraRoad *road, CameraVector actor, const CameraFocus *focus,
                                   int headingSin, int headingCos)
{
    // vcMakeFarWatchTgtPos looks along Harry's heading and uses the nearby
    // enemy's distance and height anchor when available.
    const int distance[] = {11468, 22528, 40960, 40960};
    int reach = distance[road->type & 3];
    int watchY = actor.y-3276;
    if (focus) {
        int range = focus->distance;
        int offset = range < 6963 ? range*2867/6963 : 2867;
        reach = clamp(range-offset, 1638, reach);
        int heightLimit = actor.y+range/2-2048;
        watchY = focus->watchY < heightLimit ? focus->watchY : heightLimit;
    }
    return (CameraVector){actor.x+multiply(reach, headingSin), watchY,
                          actor.z+multiply(reach, headingCos)};
}

// vcMakeIdealCamPosByHeadPos offsets from the animated head by 0.18 m
// at 140 degrees. Close enemies reduce head motion for a steadier view.
CameraVector cameraSelfView(CameraAim *aim, const CameraRoad *road, const CameraSubject *subject,
                            const CameraHead *head, const CameraFocus *focus, int dt)
{
    int heading = head->heading;
    int offset = heading+1592;
    CameraVector eye = {head->position.x+multiply(737, angleSin(offset)), head->position.y+286,
                        head->position.z+multiply(737, angleSin(offset+1024))};
    CameraVector target = farWatchTarget(road, subject->position, focus, angleSin(heading), angleSin(heading+1024));
    CameraPose pose = {eye.x, eye.y, eye.z, target.x, target.y, target.z};
    int weight = focus ? clamp((focus->distance-8192)/2,0,4096) : 4096;
    CameraHeadWatch blend = cameraBlendHead(&pose, head, weight, focus != NULL);
    cameraLimitRoadWatch(road, &pose, 224);
    trackAim(aim, NULL, pose, subject, false, blend, 224, 0, 0, dt);
    return eye;
}

bool cameraFarWatch(const CameraRoad *road, CameraVector actor, const CameraFocus *focus,
                    int headingSin, int headingCos, CameraVector *watch)
{
    if (cameraRoadMode(road) > CameraSettle) return false;
    *watch = farWatchTarget(road, actor, focus, headingSin, headingCos);
    return true;
}

void cameraStartDoorRail(CameraDoorRail *rail, CameraVector ground, int heading)
{
    ground.y -= 7987; // Camera height above the doorway floor is 1.95 m.
    *rail = (CameraDoorRail){.anchor = ground, .heading = heading, .active = true};
}

bool cameraTickDoorRail(CameraDoorRail *rail, CameraMotion *motion, const CameraRoad *road,
                        const CameraSubject *subject, const CameraFocus *focus,
                        int dt, bool farWatch, CameraPose *watch)
{
    enum { MaxDistance = 9420, ReleaseAngle = 796 }; // 2.3 m and 70 degrees.
    if (!rail->active) return false;
    CameraVector actor = subject->position;
    int dx = actor.x-rail->anchor.x, dz = actor.z-rail->anchor.z;
    int distance = roadLength(dx, 0, dz);
    int bearing = distance > 2048 ? abs(normalizeAngle(subject->heading-direction(dx, dz))) : 0;
    rail->elapsed += dt;
    if (distance > MaxDistance || bearing > ReleaseAngle ||
        (rail->elapsed > 4915 && focus && focus->distance < 4915)) {
        rail->active = false;
        return false;
    }

    bool initial = !motion->active;
    int turn = normalizeAngle(subject->heading-rail->heading);
    int sweep = abs(turn) > 512 ? multiply(abs(turn)-512, 5461) : 0;
    int forward = initial ? -5324 : 3072+multiply(-2867, angleSin(sweep+1024));
    int lateral = initial ? 0 : multiply(-2457, angleSin(turn));
    CameraVector ideal = offsetHeading(rail->anchor, rail->heading, forward);
    ideal = offsetHeading(ideal, rail->heading+1024, lateral);
    int farRate = farWatch ? 4096 : 3686-distance*3686/MaxDistance;
    if (!farWatch) farRate = farRate*(ReleaseAngle-bearing)/ReleaseAngle;
    if (initial) {
        *motion = (CameraMotion){.target = ideal, .eye = ideal, .active = true,
                                 .idealHeading = normalizeAngle(rail->heading+2048), .exclusionRadius = -1};
    } else {
        if (farRate) {
            motion->target = ideal;
            motion->exclusionRadius = -1;
        } else {
            motion->target = limitTargetStep(motion->target, ideal, maxTargetStep(subject, dt));
        }
        cameraAdvanceEye(motion, dt);
    }
    motion->road = road;

    int sine = angleSin(subject->heading), cosine = angleSin(subject->heading+1024);
    *watch = followWatch(road, motion->eye, actor.x, actor.z, actor.y, sine, cosine, true);
    if (farRate) {
        CameraVector far = farWatchTarget(road, actor, focus, sine, cosine);
        watch->watchX += multiply(farRate, far.x-watch->watchX);
        watch->watchY += multiply(farRate, far.y-watch->watchY);
        watch->watchZ += multiply(farRate, far.z-watch->watchZ);
    }
    return true;
}
