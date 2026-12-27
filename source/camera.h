#ifndef SH1_CAMERA_H
#define SH1_CAMERA_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "map_overlay.h"

typedef struct CameraPose {
    int x, y, z, watchX, watchY, watchZ;
} CameraPose;

typedef struct { int16_t minX, maxX, minZ, maxZ; } CameraArea;
typedef struct {
    CameraArea switching, movement;
    uint8_t flags, type;
    int8_t maxY, minY, watchY;
    uint8_t mode, pitch, yaw;
} CameraRoad;

typedef enum { CameraChase, CameraSettle, CameraFixedAngle } CameraRoadMode;
static inline CameraRoadMode cameraRoadMode(const CameraRoad *road) { return road->mode >> 4; }

enum { CameraMaxRoads = 99, CameraNoRoad = -1 };
typedef struct { unsigned count; CameraRoad roads[CameraMaxRoads]; } CameraRoads;
typedef struct { int x, y, z; } CameraVector;
typedef struct { int accelXZ, accelY, maxXZ, maxY; } CameraMoveParams;
typedef struct {
    CameraPose target;
    bool active, warpEye, warpWatch;
    int maxYawSpeed; // Event_CameraLookAtSet uses zero for the default.
} CameraOverride;
typedef struct {
    int pitch, yaw, pitchSpeed, yawSpeed;
    bool active;
    int roll, rollSpeed;
    int basePitch, baseYaw; // World rotation of the frame in which aim is tracked.
} CameraAim;
typedef struct {
    CameraVector target, eye, velocity;
    const CameraRoad *road;
    bool active;
    int idealHeading, exclusionRadius;
    CameraAim aim;
} CameraMotion;

typedef struct {
    CameraVector position;
    int topY, heading, speed, angularSpeed;
    bool nearEnemy;
} CameraSubject;

typedef struct { int distance, watchY; } CameraFocus;
typedef enum { CameraHeadOther, CameraHeadIdle, CameraHeadWalk, CameraHeadRun,
               CameraHeadTurn, CameraHeadLook, CameraHeadFall } CameraHeadMotion;
typedef struct {
    CameraVector position;
    int16_t rotation[3][3];
    int heading;
    CameraHeadMotion motion;
} CameraHead;
typedef struct { int weight, roll; } CameraHeadWatch;
typedef struct {
    CameraVector anchor;
    int heading, elapsed;
    bool active;
} CameraDoorRail;

bool cameraLoadRoads(FILE *file, unsigned map, CameraRoads *out);
int cameraSelectRoad(const CameraRoads *map, int old, int x, int z, int heading, bool nearEnemy);
bool cameraTickRoad(CameraMotion *motion, const CameraRoads *map, int index,
                    const CameraSubject *subject, int dt, bool farWatch);
bool cameraWarpRoadFromScene(CameraMotion *motion, const CameraRoads *map, int index,
                             const CameraSubject *subject, CameraVector eye, int previousHeading, int dt);
void cameraResumeFromScene(CameraMotion *motion, const CameraRoad *road,
                           const CameraSubject *subject, CameraPose view, CameraVector target);
void cameraStartDoorRail(CameraDoorRail *rail, CameraVector ground, int heading);
bool cameraTickDoorRail(CameraDoorRail *rail, CameraMotion *motion, const CameraRoad *road,
                        const CameraSubject *subject, const CameraFocus *focus,
                        int dt, bool farWatch, CameraPose *watch);
CameraPose cameraRoadWatch(const CameraRoad *road, CameraVector eye, int x, int z, int bottomY,
                           int headingSin, int headingCos);
void cameraLimitRoadWatch(const CameraRoad *road, CameraPose *view, int projection);
void cameraAdvanceEye(CameraMotion *motion, int dt);
void cameraAdvanceEyeWithParams(CameraMotion *motion, int dt, const CameraMoveParams *params);
void cameraTickScenePose(CameraMotion *motion, const CameraSubject *subject,
                         const CameraOverride *scene, unsigned speedShift, int dt);
void cameraTrackRoadAim(CameraMotion *motion, CameraPose wanted, const CameraSubject *subject,
                        bool frameActor, int projection, int dt);
bool cameraTrackAim(CameraAim *aim, CameraPose wanted, const CameraSubject *subject,
                    bool frameActor, int dt);
int cameraEventProjection(int rate);
int cameraDoorHeadWeight(CameraVector eye, const CameraHead *head, const CameraFocus *focus);
CameraVector cameraSelfView(CameraAim *aim, const CameraRoad *road, const CameraSubject *subject,
                            const CameraHead *head, const CameraFocus *focus, int dt);
CameraHeadWatch cameraBlendHead(CameraPose *watch, const CameraHead *head, int weight, bool nearEnemy);
void cameraTrackDoorAim(CameraAim *aim, CameraPose wanted, const CameraSubject *subject,
                        CameraHeadWatch headWatch, int dt);
CameraPose cameraOrientedView(CameraVector eye, const CameraAim *aim, CameraVector *up);
CameraPose cameraAimView(CameraVector eye, const CameraAim *aim);
CameraPose cameraInitialView(const CameraSubject *subject);
bool cameraFocusEnemy(CameraVector actor, CameraVector enemy, int watchY, CameraFocus *focus);
bool cameraFarWatch(const CameraRoad *road, CameraVector actor, const CameraFocus *focus,
                    int headingSin, int headingCos,
                    CameraVector *watch);

#endif
