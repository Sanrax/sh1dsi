// SPDX-License-Identifier: GPL-3.0-only
// Animation interpolation adapted from Anim_BonesUpdate.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include "player.h"
#include "actor.h"
#include "collision.h"
#include "room_catalog.h"
#include "statue.h"
#include "cinematic.h"
#include "church_bell.h"
#include "pickup.h"
#include "phone.h"
#include "locker_body.h"
#include "locker_camera.h"
#include "boiler_gate.h"
#include "shotgun_stall.h"
#include "weapon.h"
#include "options.h"
#include "fixed_angle.h"
#include "arena.h"
#include "room_picker.h"
#include "split_head.h"
#include "enemy.h"
#include "field_audio.h"
#include "radio.h"
#include "particles.h"
#include "valve.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t commands;
    uint32_t parameters[2][3];
} VertexPair;
enum { RightHandBatch = 128 };

static ActorBone bones[18];
enum { Idle, TurnLeft, TurnRight, WalkForward, WalkBackward, Kneel, Rise, Pour,
       DescendLadder, AscendLadder, Gesture, SlotInsert, PhoneReach, PhoneHang, DrainKneel, DrainRise,
       ValveClip, LockerReach, LockerHold, ShotgunReach, ShotgunRise, BoilerDescent,
       ArenaDeath, ArenaBiteDeath, HurtFront, HurtBack, HurtRight, HurtLeft,
       ChurchCall, ChurchStep, ChurchListen, RunForward, StepLeft, StepRight, QuickTurn, JumpBackward,
       GrabFront, GrabBack, GrabReleaseFront, GrabReleaseBack, PushBack, PushFront, RestLook, Exhausted,
       StopRight, StopLeft, Stumble, Kick, Stomp, FallBackward };
static const unsigned firstFrame[] = {0, 40, 53, 66, 89, 113, 128, 140, 189, 226, 263, 310, 331, 380, 409, 424, 436,
                                      436+ValveFrames, 448+ValveFrames, 456+ValveFrames, 471+ValveFrames, 483+ValveFrames,
                                      540+ValveFrames, 540+ValveFrames, 576+ValveFrames, 591+ValveFrames,
                                      606+ValveFrames, 619+ValveFrames,
                                      632+ValveFrames, 677+ValveFrames, 699+ValveFrames, 703+ValveFrames,
                                      723+ValveFrames, 748+ValveFrames, 773+ValveFrames,
                                      785+ValveFrames, 793+ValveFrames, 811+ValveFrames, 829+ValveFrames, 847+ValveFrames,
                                      // Arena push reactions reuse the courtyard grab buffer.
                                      [PushBack] = 793+ValveFrames, [PushFront] = 816+ValveFrames,
                                      [RestLook] = 865+ValveFrames, [Exhausted] = 938+ValveFrames,
                                      [StopRight] = 963+ValveFrames, [StopLeft] = 973+ValveFrames,
                                      [Stumble] = 983+ValveFrames, [Kick] = 993+ValveFrames, [Stomp] = 1021+ValveFrames,
                                      [FallBackward] = 1039+ValveFrames};
static const unsigned frameCount[] = {40, 13, 13, 23, 24, 15, 12, 49, 37, 37, 47, 21, 49, 29, 15, 12,
                                      ValveFrames, 12, 8, 15, 12, 57, 36, 11, 15, 15, 13, 13, 45, 22, 4,
                                      20, 25, 25, 12, 8, 18, 18, 18, 18, [PushBack] = 23, [PushFront] = 29,
                                      [RestLook] = 73, [Exhausted] = 25, [StopRight] = 10, [StopLeft] = 10, [Stumble] = 10,
                                      [Kick] = 28, [Stomp] = 18, [FallBackward] = 39};
static const unsigned frameRate[] = {10, 15, 15, 22, 23, 15, 15, 15, 18, 18, 9, [DrainKneel] = 15, [DrainRise] = 15,
                                    [ShotgunReach] = 15, [ShotgunRise] = 15, [BoilerDescent] = 20,
                                    [ArenaDeath] = 10, [ArenaBiteDeath] = 3,
                                    [RunForward] = 30, [StepLeft] = 30, [StepRight] = 30, [QuickTurn] = 28,
                                    [JumpBackward] = 10, [GrabFront] = 18, [GrabBack] = 18, [GrabReleaseFront] = 18, [GrabReleaseBack] = 18,
                                    [RestLook] = 7, [Exhausted] = 0, [StopRight] = 15, [StopLeft] = 15, [Stumble] = 15,
                                    [Kick] = 20, [Stomp] = 20, [FallBackward] = 20};
static const unsigned blendRate[] = {5, 50, 50, 50, 20, 10, 10, 10, 10, 10, 10, [DrainKneel] = 10, [DrainRise] = 10,
                                    [ShotgunReach] = 10, [ShotgunRise] = 10, [BoilerDescent] = 10,
                                    [ArenaDeath] = 10, [ArenaBiteDeath] = 1,
                                    [HurtFront] = 10, [HurtBack] = 10, [HurtRight] = 10, [HurtLeft] = 10,
                                    [RunForward] = 20, [StepLeft] = 50, [StepRight] = 50, [QuickTurn] = 50,
                                    [JumpBackward] = 10, [GrabFront] = 8, [GrabBack] = 8, [GrabReleaseFront] = 8, [GrabReleaseBack] = 8,
                                    [PushBack] = 10, [PushFront] = 10, [RestLook] = 50, [Exhausted] = 5,
                                    [StopRight] = 50, [StopLeft] = 50, [Stumble] = 50, [Kick] = 5, [Stomp] = 5, [FallBackward] = 30};
static int8_t frames[1078+ValveFrames][156];
static const unsigned scripted[] = {
    [PlayerKneel] = Kneel, [PlayerRise] = Rise, [PlayerPour] = Pour,
    [PlayerGesture] = Gesture, [PlayerScriptedWalk] = WalkForward, [PlayerScriptedRun] = RunForward,
    [PlayerScriptedTurnLeft] = TurnLeft, [PlayerScriptedTurnRight] = TurnRight,
    [PlayerDrainKneel] = DrainKneel, [PlayerDrainRise] = DrainRise,
    [PlayerShotgunReach] = ShotgunReach, [PlayerShotgunRise] = ShotgunRise,
    [PlayerBoilerDescent] = BoilerDescent
};
static int ladderAge = -1;
static int ladderHeight;
static RoomId ladderTower;
static bool ladderAscending, ladderAscentReady;
static const CameraPose ladderDescentView = {-231055, -23224, -226877, -231014, -7659, -221839};
static const CameraPose ladderAscentView = {-232407, -7249, -225812, -227041, -22528, -223477};
enum { LadderAscentMotion = 51 };
static ActorVertex vertices[384];
static ActorCorner corners[1500];
static ActorBatch batches[30];
static VertexPair *pairs;
static uint16_t vertexCount, batchCount;
static unsigned idleTicks, runSteps;
static int runDistance;
static int exhaustion;
static unsigned clip, frameQ12, blendQ12, blendFrom, tickFraction;
static int x = -409605, z = 81765, yaw = 1024;
// Reserve roads only for the packaged overlays, independent of their PS1 IDs.
static const CameraRoads *roadsByMap[MapOverlayCount];
static int roadIndex = CameraNoRoad;
static int sampledRoadX, sampledRoadZ, sampledRoadHeading;
static bool sampledNearEnemy;
static MapOverlay cameraOverlay;
static bool cameraSearch, selfRequested;
static CameraAim selfAim;
static CameraVector selfEye;
static int cameraEventRate;
static CameraMotion roadCamera;
static LockerCameraState lockerCamera;
static CameraDoorRail arrivalRail;
static const CameraPose arenaIntroView = {80773, -21299, -113049, 80773, -13516, -98304};
static const CameraPose chancelCamera = {80158, -11919, 97935, 84746, 3768, 99205};
static int hurtVelocity, hurtDirection;
static int speed, moveHeading;
static bool ready, halfFrame, quickTurnRequested;
static int jumpOffset, fallSpeed;
static int quickTurnTarget;

static CameraPose renderedView;
static CameraPose mapView;
static int mapProjection;
static bool chancelView;
static const CameraPose slotView = {248176, -3399, 75120, 232529, -5939, 79216};

static int limitToRoad(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static bool playerCameraFocus(CameraFocus *focus)
{
    if (roomCurrent() == SplitHeadArena)
        return !arenaIntroActive() && splitHeadCameraFocus(x, z, focus);
    return enemyCameraFocus(x, z, focus);
}

static void trackRoadAim(const CameraSubject *subject, int dt)
{
    if (!roadCamera.active) return;
    CameraVector actor = subject->position;
    int sine = sinLerp(subject->heading*8), cosine = cosLerp(subject->heading*8);
    CameraSubject framed = *subject;
    // vcMoveAndSetCamera raises the subject's lower bound by 0.5 m
    // as the camera transitions into a cutscene.
    framed.position.y += (-cameraEventRate-1)/2;
    CameraPose wanted = cameraRoadWatch(roadCamera.road, roadCamera.eye, actor.x, actor.z,
                                        framed.position.y, sine, cosine);
    CameraVector search;
    CameraFocus focus;
    bool searchAllowed = cameraSearch && !cameraEventRate;
    bool nearEnemy = searchAllowed && playerCameraFocus(&focus);
    bool lookingAhead = searchAllowed &&
                        cameraFarWatch(roadCamera.road, actor, nearEnemy ? &focus : NULL, sine, cosine, &search);
    if (lookingAhead) {
        wanted.watchX = search.x;
        wanted.watchY = search.y;
        wanted.watchZ = search.z;
    }
    bool arena = roomCurrent() == SplitHeadArena;
    cameraLimitRoadWatch(roadCamera.road, &wanted, arena ? cameraEventProjection(cameraEventRate) : 224);
    bool frameActor = !lookingAhead && cameraRoadMode(roadCamera.road) != CameraFixedAngle;
    if (frameActor && cameraEventRate && arena)
        cameraTrackEventAim(&roadCamera.aim, wanted, &framed, cameraEventRate, dt);
    else cameraTrackAim(&roadCamera.aim, wanted, &framed, frameActor, dt);
}

static CameraSubject roadSubject(int dt, int yawDelta)
{
    int ground = collisionFloor(x, z).height + jumpOffset;
    return (CameraSubject){{x, ground, z}, ground-6963, yaw, speed, dt ? yawDelta*4096/dt : 0, false};
}

static void buildPlayerPose(ActorMatrix *pose, unsigned count, const ActorMatrix *root);
static const ActorMatrix *rightHand(ActorMatrix pose[11], int sine, int cosine, int floor);

static ActorMatrix headMatrix(CameraVector p)
{
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    ActorMatrix root = {.r = {{cosine,0,sine},{0,4096,0},{-sine,0,cosine}},
                        .t = {p.x>>4,p.y>>4,p.z>>4}};
    ActorMatrix pose[3];
    buildPlayerPose(pose, 3, &root);
    return pose[2];
}

static CameraVector headPoint(const ActorMatrix *head, int offsetQ8)
{
    int16_t offset[3] = {0,offsetQ8,0};
    return (CameraVector){16*(head->t[0]+actorDot(head->r[0],offset)),
                          16*(head->t[1]+actorDot(head->r[1],offset)),
                          16*(head->t[2]+actorDot(head->r[2],offset))};
}

CameraVector playerHeadPosition(int offsetQ8)
{
    ActorMatrix head = headMatrix(roadSubject(0,0).position);
    return headPoint(&head,offsetQ8);
}

static CameraHead playerCameraHead(const CameraSubject *subject)
{
    ActorMatrix head = headMatrix(subject->position);
    // vcMakeHeroHeadPos samples 0.1 m above the head bone and raises that point another 0.3 m.
    static const CameraHeadMotion animations[RunForward+1] = {
        [Idle] = CameraHeadIdle, [WalkForward] = CameraHeadWalk, [RunForward] = CameraHeadRun,
        [TurnLeft] = CameraHeadTurn, [TurnRight] = CameraHeadTurn, [Gesture] = CameraHeadLook
    };
    CameraHead result = {
        .position = headPoint(&head,-25),
        .heading = yaw,
        .motion = clip == RestLook ? CameraHeadLook : clip == Exhausted ? CameraHeadIdle :
                  clip <= RunForward ? animations[clip] : CameraHeadOther
    };
    result.position.y -= 1228;
    memcpy(result.rotation, head.r, sizeof result.rotation);
    return result;
}

static bool tickArrivalRail(const CameraRoads *roads, const CameraSubject *subject,
                            const CameraFocus *focus, int dt)
{
    CameraHead head;
    int weight = 0;
    if (roadCamera.active && ready) {
        head = playerCameraHead(subject);
        weight = cameraDoorHeadWeight(roadCamera.eye, &head, focus);
    }
    CameraPose watch;
    if (!cameraTickDoorRail(&arrivalRail, &roadCamera, &roads->roads[roadIndex],
                           subject, focus, dt, cameraSearch, &watch)) return false;
    CameraHeadWatch headWatch = weight ? cameraBlendHead(&watch, &head, weight, focus != NULL)
                                     : (CameraHeadWatch){0};
    cameraLimitRoadWatch(roadCamera.road, &watch, 224);
    cameraTrackDoorAim(&roadCamera.aim, watch, subject, headWatch, dt);
    return true;
}

static bool tickRoad(const CameraRoads *roads, const CameraSubject *subject, int dt)
{
    cameraEventRate = cameraEventRate > dt ? cameraEventRate-dt : 0;
    if (!cameraTickRoad(&roadCamera, roads, roadIndex, subject, dt, cameraSearch && !cameraEventRate)) return false;
    trackRoadAim(subject, dt);
    return true;
}

static const CameraRoads *selectArrivalRoad(void)
{
    cameraOverlay = roomOverlay(roomCurrent());
    const CameraRoads *roads = roadsByMap[cameraOverlay];
    roadIndex = cameraSelectRoad(roads, CameraNoRoad, x, z, yaw, false);
    return roads;
}

static bool startArrivalCamera(RoomCameraArrival arrival)
{
    const CameraRoads *roads = selectArrivalRoad();
    if (roadIndex == CameraNoRoad) return false;
    const CameraSubject subject = roadSubject(0, 0);
    if (arrival == CameraArrivalRail) {
        cameraStartDoorRail(&arrivalRail, subject.position, yaw);
        if (tickArrivalRail(roads, &subject, NULL, 0)) return true;
        arrivalRail.active = false;
    }
    // GameBoot starts the warped road on a single VBlank.
    return tickRoad(roads, &subject, 4096/60);
}

int playerRoadHeading(void)
{
    return roadCamera.active ? roadCamera.idealHeading : ((yaw+2048)&4095);
}

bool playerAdvanceSceneEye(CameraVector target, const CameraMoveParams *params, int dt)
{
    if (!roadCamera.active) return false;
    roadCamera.target = target;
    cameraAdvanceEyeWithParams(&roadCamera, dt, params);
    const CameraSubject subject = roadSubject(0, 0);
    trackRoadAim(&subject, dt);
    return true;
}

void playerResumeSceneCamera(CameraPose scene, int previousHeading, int dt, int eventRate)
{
    const CameraRoads *roads = selectArrivalRoad();
    const CameraSubject subject = roadSubject(0, 0);
    CameraVector eye = {scene.x, scene.y, scene.z};
    if (cameraWarpRoadFromScene(&roadCamera, roads, roadIndex, &subject, eye, previousHeading, dt)) {
        cameraEventRate = eventRate;
        trackRoadAim(&subject, 0);
    }
}

void playerContinueSceneCamera(CameraPose scene, int previousHeading, int exclusionRadius, int dt)
{
    // Keep the scripted eye and aim when the event clears manual camera control without a warp.
    const CameraRoads *roads = selectArrivalRoad();
    if (roadIndex == CameraNoRoad) return;
    const CameraSubject subject = roadSubject(0, 0);
    CameraVector eye = {scene.x, scene.y, scene.z};
    cameraResumeFromScene(&roadCamera, &roads->roads[roadIndex], &subject, scene, eye);
    roadCamera.idealHeading = previousHeading;
    roadCamera.exclusionRadius = exclusionRadius;
    cameraEventRate = 4096;
    if (cameraTickRoad(&roadCamera, roads, roadIndex, &subject, dt, false))
        trackRoadAim(&subject, dt);
}

void playerFinishArenaIntro(bool skipped)
{
    // MAP1_S05 keeps the eye on completion and warps it only when Start skips the scene.
    int heading = playerRoadHeading();
    if (skipped) playerResumeSceneCamera(arenaIntroView, heading, 4096/20, 4096);
    else playerContinueSceneCamera(arenaIntroView, heading, roadCamera.exclusionRadius, 4096/20);
}

static bool tickLockerCamera(const CameraRoads *roads, int dt, int yawDelta)
{
    if (lockerActive() || lockerBodyActive()) return true;
    if (roadIndex == CameraNoRoad) return false;
    const CameraOverride shot = lockerCameraOverride(&lockerCamera, x, z, lockerFlags());
    if (!shot.active && !shot.warpEye) return false;
    const CameraSubject subject = roadSubject(dt, yawDelta);
    if (shot.active) {
        roadCamera.road = &roads->roads[roadIndex];
        cameraTickScenePose(&roadCamera, &subject, &shot, 0, dt);
        return true;
    }
    if (!cameraWarpRoadFromScene(&roadCamera, roads, roadIndex, &subject,
                                 roadCamera.eye, roadCamera.idealHeading, dt)) return false;
    trackRoadAim(&subject, dt);
    return true;
}

static bool tickChancelCamera(int dt)
{
    // MAP2_S01 holds the altar shot within wider bounds once it starts.
    int across = abs(x-81920), along = abs(z-97894);
    if (chancelView) {
        chancelView = across <= 4916 && along <= 4097;
        if (!chancelView)
            playerResumeSceneCamera(chancelCamera, playerRoadHeading(), dt, 0);
        return true;
    }
    chancelView = !pickupHidden(DrawbridgeKey) && across < 2867 && along < 2048;
    return chancelView;
}

static void advanceRoadCamera(int dt, int yawDelta)
{
    CameraAim previousSelf = selfAim;
    selfAim.active = false;
    RoomId room = roomCurrent();
    MapOverlay overlay = roomOverlay(room);
    if (overlay != cameraOverlay) {
        roadCamera.active = false;
        roadIndex = CameraNoRoad;
        cameraOverlay = overlay;
    }
    const CameraRoads *roads = roadsByMap[overlay];
    int heading = speed ? moveHeading : yaw;
    CameraFocus focus;
    bool nearEnemy = playerCameraFocus(&focus);
    if (roads->count && (roadIndex == CameraNoRoad || x != sampledRoadX || z != sampledRoadZ ||
                         heading != sampledRoadHeading || nearEnemy != sampledNearEnemy)) {
        roadIndex = cameraSelectRoad(roads, roadIndex, x, z, heading, nearEnemy);
        sampledRoadX = x;
        sampledRoadZ = z;
        sampledRoadHeading = heading;
        sampledNearEnemy = nearEnemy;
    }
    if (cinematicOwnsCamera() || statueCamera() || (room == SplitHeadArena && arenaIntroActive())) return;
    if (room == BalkanChurch && tickChancelCamera(dt)) return;
    if (arrivalRail.active) {
        CameraSubject subject = roadSubject(dt, yawDelta);
        subject.nearEnemy = nearEnemy;
        if (roadIndex != CameraNoRoad && tickArrivalRail(roads, &subject, nearEnemy ? &focus : NULL, dt)) return;
        arrivalRail.active = false;
    }
    if (room == OtherworldLockerRoom && tickLockerCamera(roads, dt, yawDelta)) return;
    if (ladderAge >= 0 || churchBellActive()) return;
    CameraSubject subject = roadSubject(dt, yawDelta);
    subject.nearEnemy = nearEnemy;
    if (tickRoad(roads, &subject, dt) && selfRequested && !cameraEventRate) {
        CameraHead head = playerCameraHead(&subject);
        selfAim = previousSelf;
        selfEye = cameraSelfView(&selfAim, roadCamera.road, &subject, &head, nearEnemy ? &focus : NULL, dt);
    }
}

const CameraPose *playerView(void) { return &renderedView; }

int playerMapProjection(void) { return mapProjection ? mapProjection : 224; }

void playerSetMapCamera(const CameraPose *view, int projection)
{
    mapProjection = view ? projection : 0;
    if (view) mapView = *view;
}

int playerSpeedAlong(int direction)
{
    return speed*cosLerp((moveHeading-direction)*8)>>12;
}

bool playerReady(void)
{
    return ready;
}

bool playerLoad(FILE *file)
{
    if (fread(&vertexCount, 2, 1, file) != 1 || vertexCount > 384 || !vertexCount ||
        fread(&batchCount, 2, 1, file) != 1 || batchCount > 30 || !batchCount ||
        fread(bones, sizeof bones, 1, file) != 1)
        return false;
    uint16_t clips;
    if (fread(&clips, sizeof clips, 1, file) != 1 || clips != 7)
        return false;
    unsigned count = firstFrame[clips-1] + frameCount[clips-1];
    if (fread(frames, sizeof frames[0], count, file) != count ||
        fread(vertices, sizeof(ActorVertex), vertexCount, file) != vertexCount)
        return false;
    for (int i = 1; i < 18; i++) {
        const ActorBone *b = &bones[i];
        if (b->parent < 0 || b->parent >= i || b->rotation != i-1 ||
            b->translation != ((i == 1 || i == 11) ? 0 : -1))
            return false;
    }
    for (unsigned i = 0; i < vertexCount; i++) {
        if (vertices[i].bone >= 18)
            return false;
    }
    unsigned next = 0, mostPairs = 0;
    for (unsigned i = 0; i < batchCount; i++) {
        ActorBatch *b = &batches[i];
        if (fread(b, sizeof *b, 1, file) != 1 || (b->palette & ~RightHandBatch) >= 15 ||
            (b->sides != 3 && b->sides != 4) || b->count % b->sides ||
            b->count > 1500-next || fread(corners+next, sizeof(ActorCorner), b->count, file) != b->count)
            return false;
        unsigned count = b->count/2;
        if (mostPairs < count) mostPairs = count;
        next += b->count;
    }
    for (unsigned i = 0; i < next; i++) {
        if (corners[i].vertex >= vertexCount)
            return false;
    }
    VertexPair *buffer = mostPairs ? malloc(mostPairs*sizeof(*buffer)) : NULL;
    if (mostPairs && !buffer) return false;
    free(pairs);
    pairs = buffer;
    ready = true;
    return true;
}

bool playerLoadMovement(FILE *file)
{
    char magic[4];
    unsigned count = firstFrame[GrabFront] - firstFrame[RunForward];
    unsigned extra = sizeof frames/sizeof frames[0] - firstFrame[RestLook];
    return fread(magic, 4, 1, file) == 1 && !memcmp(magic, "SHM7", 4) &&
           fread(frames+firstFrame[RunForward], sizeof frames[0], count, file) == count &&
           fread(frames+firstFrame[RestLook], sizeof frames[0], extra, file) == extra &&
           fgetc(file) == EOF && !ferror(file);
}

static int approachSpeed(int target, int amount)
{
    if (speed < target) return speed+amount < target ? speed+amount : target;
    return speed-amount > target ? speed-amount : target;
}

static void stepPlayer(int heading, int dt)
{
    moveHeading = heading;
    int sx = sinLerp(heading*8), sz = cosLerp(heading*8);
    int vx = (speed*sx) >> 12, vz = (speed*sz) >> 12;
    Floor floor = collisionFloor(x, z);
    if (floor.slopeX) {
        // Player_Control applies cos(gradient/8) twice before computing speed.
        int alpha = cosLerp((floor.slopeX/8)*8);
        vx = (((vx*alpha) >> 12)*alpha) >> 12;
    }
    if (floor.slopeZ) {
        int alpha = cosLerp((floor.slopeZ/8)*8);
        vz = (((vz*alpha) >> 12)*alpha) >> 12;
    }
    unsigned square = vx*vx + vz*vz;
    // SquareRoot0 indexes its table with a normalized eight-bit value.
    if (square >= 256) {
        unsigned shift = 24 - (__builtin_clz(square) & ~1u);
        square = (square >> shift) << shift;
    }
    int distance = ((int)sqrt32(square)*dt) >> 12;
    collisionMove(&x, &z, (sx*distance) >> 12, (sz*distance) >> 12, floor.height);
}

static RunObstacle runObstacleAhead(bool *close)
{
    CombatPoint feet = {x, collisionFloor(x, z).height, z};
    return collisionRunObstacle(feet, sinLerp(yaw*8), cosLerp(yaw*8), speed, close);
}

static bool stopping(void)
{
    return clip == StopLeft || clip == StopRight || clip == Stumble;
}

// Digital Player_LowerBodyUpdate with the native collision query.
static unsigned locomotion(PlayerMoveInput input, int dt)
{
    if (weaponSwinging() && optionsCurrent()->autoAim && roomCurrent() != SplitHeadArena) {
        ActorMatrix pose[11];
        const ActorMatrix *hand = rightHand(pose, sinLerp(yaw*8), cosLerp(yaw*8), collisionFloor(x,z).height);
        CombatPoint origin = {16*hand->t[0], 16*hand->t[1], 16*hand->t[2]};
        yaw = enemyMeleeFacing(origin, x, z, yaw, dt, lightingDark());
    }
    if (weaponLocksMovement()) {
        speed = weaponAttackSpeed(speed, dt);
        if (speed) stepPlayer(yaw, dt);
        return Idle;
    }
    if (weaponLocksWalking()) {
        input.walk = input.sidestep = 0;
        speed = 0;
    }
    int turn = input.turn, walk = input.walk;
    unsigned frame = frameQ12 >> 12;
    int acceleration = dt * 1638 / 136;
    if (stopping()) {
        int brake = acceleration/2;
        if (clip == Stumble) {
            bool close;
            brake = 2*acceleration/3;
            if (speed && runObstacleAhead(&close) != RunClear && close) brake += 4*acceleration;
        } else {
            yaw = (yaw + ((turn*4*dt)>>4)) & 4095;
        }
        speed = approachSpeed(0, brake);
        if (speed) stepPlayer(yaw, dt);
        if (frame < (clip == Stumble ? 9u : 8u)) return clip;
        speed = 0;
        return Idle;
    }
    // PlayerLowerBodyState_JumpBackward, HB_BASE keyframes 240–247.
    // Keep the horizontal sweep against the floor while the model rises.
    if (clip == JumpBackward || (input.jump && (clip == Idle || clip == RestLook || clip == Exhausted ||
        clip == TurnLeft || clip == TurnRight ||
        (clip == WalkBackward && (frame < 2 || frame == 20 || frame == 21))))) {
        if (clip != JumpBackward) {
            frame = 0;
            fallSpeed = -2*4096;
        }
        if (frame >= 6 && jumpOffset == 0) {
            speed = 0;
            return Idle;
        }
        speed = frame < 5 ? 9216 : approachSpeed(0, 2*acceleration);
        if (speed) stepPlayer(yaw+2048, dt);
        fallSpeed += dt*98/10;
        jumpOffset += (fallSpeed*dt) >> 12;
        if (jumpOffset >= 0) jumpOffset = fallSpeed = 0;
        return JumpBackward;
    }
    if (clip == QuickTurn) {
        if (yaw != quickTurnTarget) {
            speed = approachSpeed(0, dt*2048/136);
        }
        if (!blendQ12 && yaw != quickTurnTarget) {
            unsigned delta = (dt*24) >> 4;
            unsigned remaining = (quickTurnTarget-yaw)&4095;
            yaw = (yaw+(remaining < delta ? remaining : delta))&4095;
            if (yaw == quickTurnTarget) speed = 5734;
        }
        if (frame < 11 || yaw != quickTurnTarget) {
            if (speed) stepPlayer(yaw, dt);
            return QuickTurn;
        }
    } else if (quickTurnRequested) {
        quickTurnRequested = false;
        quickTurnTarget = (yaw+2048)&4095;
        return QuickTurn;
    }
    if (clip == StepLeft || clip == StepRight) {
        if (frame < 22 || input.sidestep == (clip == StepLeft ? -1 : 1)) {
            if (speed > 5120 || (frame >= 5 && frame <= 16)) speed = approachSpeed(5120, acceleration);
            else if (frame >= 17) speed = approachSpeed(0, acceleration);
            if (speed) stepPlayer(yaw+(clip == StepLeft ? -1024 : 1024), dt);
            return clip;
        }
    }
    if (input.sidestep)
        return input.sidestep < 0 ? StepLeft : StepRight;
    int direction = clip == WalkForward || clip == RunForward ? 1 : clip == WalkBackward ? -1 : 0;
    bool run = input.run && walk > 0;
    if (clip == RunForward && !blendQ12) {
        // The PS1 checks impact only after ten metres of actual travel.
        if (runDistance >= 10*4096) {
            bool close;
            RunObstacle obstacle = runObstacleAhead(&close);
            if (obstacle != RunClear) return obstacle == RunLowObstacle ? StopLeft : Stumble;
        }
        // Release forward at speed after five footfalls. Keep running
        // to the next planted foot (HB_BASE 33-34 or 43-44).
        if (walk <= 0 && runSteps >= 5 && speed >= 12800) {
            if (frame == 7 || frame == 8) return StopLeft;
            if (frame == 17 || frame == 18) return StopRight;
            walk = 1;
            run = true;
        }
    }
    if (direction && walk == direction) {
        int limit = run ? mapRunSpeed(roomOverlay(roomCurrent()), x, z) : direction > 0 ? 5734 : 4710;
        if (run) {
            int change = speed < 14336 ? dt * 3072 / 136 : dt/4;
            speed = approachSpeed(limit, speed > limit ? acceleration : change);
        } else if (speed > limit) {
            speed = approachSpeed(limit, acceleration);
        } else if (!speed || direction < 0 || frameQ12 >= 4096) {
            speed += acceleration;
            if (speed > limit) speed = limit;
        }
    } else if (speed) {
        speed = approachSpeed(0, 2*acceleration);
    }
    if (speed) walk = direction;
    int turnRate = run ? 4 : walk > 0 ? 5 : walk < 0 ? -4 : 7;
    if (walk < 0 && optionsCurrent()->reverseRetreat) turnRate = -turnRate;
    yaw = (yaw + ((turn * turnRate * dt) >> 4)) & 4095;
    if (speed) {
        int startX = x, startZ = z;
        stepPlayer(yaw+(walk < 0 ? 2048 : 0), dt);
        if (run && runDistance < 10*4096) {
            int dx = x-startX, dz = z-startZ;
            runDistance += sqrt32(dx*dx+dz*dz);
        }
    }
    if (run) return RunForward;
    if (walk) return walk > 0 ? WalkForward : WalkBackward;
    return turn < 0 ? TurnLeft : turn > 0 ? TurnRight : Idle;
}

bool playerStopped(void)
{
    return speed == 0;
}

bool playerLoadSlot(FILE *file)
{
    return fread(frames+firstFrame[SlotInsert], sizeof frames[0], frameCount[SlotInsert], file)
        == frameCount[SlotInsert];
}

void playerSlotFrame(unsigned frame, unsigned blend)
{
    if (clip != SlotInsert) blendFrom = firstFrame[clip] + (frameQ12 >> 12);
    clip = SlotInsert;
    frameQ12 = frame;
    blendQ12 = blend;
}

bool playerLoadPhoneAnimation(FILE *file)
{
    unsigned count = frameCount[PhoneReach]+frameCount[PhoneHang];
    return fread(frames+firstFrame[PhoneReach], sizeof frames[0], count, file) == count;
}

bool playerLoadDrainAnimation(FILE *file)
{
    unsigned count = frameCount[DrainKneel]+frameCount[DrainRise];
    return fread(frames+firstFrame[DrainKneel], sizeof frames[0], count, file) == count;
}

bool playerLoadShotgunAnimation(FILE *file)
{
    unsigned count = frameCount[ShotgunReach]+frameCount[ShotgunRise];
    return fread(frames+firstFrame[ShotgunReach], sizeof frames[0], count, file) == count;
}

bool playerLoadBoilerDescent(FILE *file)
{
    unsigned count = frameCount[BoilerDescent];
    return fread(frames+firstFrame[BoilerDescent], sizeof frames[0], count, file) == count;
}

bool playerLoadLockerAnimation(FILE *file)
{
    unsigned count = frameCount[LockerReach]+frameCount[LockerHold];
    return fread(frames+firstFrame[LockerReach], sizeof frames[0], count, file) == count;
}

bool playerLoadValveAnimation(FILE *file)
{
    return fread(frames+firstFrame[ValveClip], sizeof frames[0], ValveFrames, file) == ValveFrames;
}

void playerPhoneFrame(bool hang, unsigned frame, unsigned blend)
{
    unsigned next = hang ? PhoneHang : PhoneReach;
    if (clip != next) blendFrom = firstFrame[clip] + (frameQ12 >> 12);
    clip = next;
    frameQ12 = frame;
    blendQ12 = blend;
}

bool playerLoadPour(FILE *file)
{
    return fread(frames+firstFrame[Pour], sizeof frames[0], frameCount[Pour], file) == frameCount[Pour];
}

static unsigned gestureRate, gestureBlend;

bool playerLoadGesture(FILE *file, unsigned count, unsigned rateTenths, unsigned blend)
{
    // Map events share a single animation slot and hold the last key.
    unsigned first = firstFrame[Gesture], limit = frameCount[Gesture];
    if (!count || count > limit || fread(frames+first, sizeof frames[0], count, file) != count)
        return false;
    for (unsigned i = count; i < limit; ++i)
        memcpy(frames[first+i], frames[first+count-1], sizeof frames[0]);
    gestureRate = rateTenths;
    gestureBlend = blend;
    return true;
}

bool playerLoadLadder(FILE *file, bool ascent)
{
    unsigned count = frameCount[DescendLadder] + (ascent ? frameCount[AscendLadder] : 0);
    if (fread(frames+firstFrame[DescendLadder], sizeof frames[0], count, file) != count) return false;
    ladderAscentReady = ascent;
    return true;
}

bool playerLadderActive(void)
{
    return ladderAge >= 0;
}

void playerLadderCancel(void)
{
    ladderAge = -1;
}

static bool onLadder(void)
{
    return ladderAge >= (ladderAscending ? LadderAscentMotion : 0);
}

bool playerActionDone(PlayerAction action)
{
    return clip == scripted[action] &&
           frameQ12 == (frameCount[clip]-1)*4096;
}

static const ActorMatrix *rightHand(ActorMatrix pose[11], int sine, int cosine, int floor)
{
    ActorMatrix root = {.r = {{cosine,0,sine},{0,4096,0},{-sine,0,cosine}},
                        .t = {x>>4,floor>>4,z>>4}};
    buildPlayerPose(pose, 11, &root);
    return &pose[10];
}

static void strikeFrom(const MeleeStrike *strike, const ActorMatrix *joint)
{
    static bool blood;
    if (strike->start) blood = false;
    CombatPoint origin = {16*joint->t[0], 16*joint->t[1], 16*joint->t[2]};
    CombatPoint tip = {origin.x+16*actorDot(joint->r[0],strike->tip),
                       origin.y+16*actorDot(joint->r[1],strike->tip),
                       origin.z+16*actorDot(joint->r[2],strike->tip)};
    CombatAim aim = combatAimAt(origin, tip);
    CombatPoint impact;
    bool hit = roomCurrent() == SplitHeadArena ? splitHeadMelee(strike, aim, x, z, &impact) :
                                               enemyMelee(strike, aim, &impact);
    if (hit && !strike->finisher) weaponMotorContact();
    if (hit && !blood) {
        particlesBlood(impact, strike->blood);
        if (strike->finisher) fieldAudioPlay(FootImpact);
        blood = true;
    }
}

void playerMelee(const MeleeStrike *strike)
{
    ActorMatrix pose[11];
    strikeFrom(strike, rightHand(pose, sinLerp(yaw*8), cosLerp(yaw*8), collisionFloor(x,z).height));
}

static struct {
    unsigned held, target, request;
    bool pending, started;
} finish;

// Preserve presses between simulation ticks. The original input history
// distinguishes a release in the first three samples from a four-sample hold.
bool playerFinishInput(bool available, bool action)
{
    if (!available || clip == RunForward || clip == QuickTurn || stopping()) {
        finish.held = 0;
        finish.pending = false;
        return false;
    }
    if (!action && !finish.held && !finish.pending) return false;
    CombatPoint feet = {x,collisionFloor(x,z).height,z};
    int target = enemyFinishTarget(feet, yaw);
    if (target < 0) {
        finish.held = 0;
        finish.pending = false;
        return false;
    }
    finish.pending |= action;
    if (!halfFrame) return true;
    if (finish.pending) finish.held++;
    bool release = !finish.pending;
    finish.pending = false;
    if (release || finish.held == 4) {
        finish.target = target;
        finish.request = release ? Kick : Stomp;
        finish.held = 0;
        finish.started = false;
        weaponInterrupt();
    }
    return true;
}

static void finishTick(void)
{
    // USA 1.1 attack records 8 and 9, using HarryBone_RightFoot.
    bool kick = clip == Kick;
    int first = kick ? 13 : 8;
    int last = kick ? 20 : 13;
    int key = frameQ12 >> 12;
    bool active = key >= first && key <= last;
    CombatPoint target;
    bool tracking = enemyFinishPosition(finish.target, &target);
    if (!tracking && !active) return;
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    ActorMatrix root = {.r = {{cosine,0,sine},{0,4096,0},{-sine,0,cosine}},
                        .t = {x>>4,collisionFloor(x,z).height>>4,z>>4}};
    ActorMatrix pose[18];
    buildPlayerPose(pose, 18, &root);
    const ActorMatrix *foot = &pose[17];
    if (tracking) {
        int heading = combatDirection(target.x-16*foot->t[0], target.z-16*foot->t[2]);
        int delta = ((heading-yaw+2048)&4095)-2048;
        if (abs(delta) >= 96) yaw = (yaw+(delta < 0 ? -96 : 96))&4095;
    }
    if (active) {
        MeleeStrike strike = {.attack={0,kick ? 2048 : 409,100,first,last,{819,1228,1638},false},
                              .frame=frameQ12, .tip={0,60,134}, .blood=kick ? 2 : 3,
                              .start=!finish.started, .finisher=true};
        strikeFrom(&strike,foot);
        finish.started = true;
    }
}

static void shotFlash(int sine, int cosine, int floor)
{
    lightingFlash();
    // Original effect anchors on HarryBone_RightHand (func_8006342C).
    static const int16_t offsets[][3] = {
        [ItemHandgun-ItemHandgun] = {2,-15,71},
        [ItemHuntingRifle-ItemHandgun] = {-2,-35,221},
        [ItemShotgun-ItemHandgun] = {3,-18,109}
    };
    ItemId item = weaponEquipped();
    const int16_t *offset = offsets[item-ItemHandgun];
    ActorMatrix pose[11];
    const ActorMatrix *hand = rightHand(pose, sine, cosine, floor);
    CombatPoint flash = {16*(hand->t[0]+actorDot(hand->r[0],offset)),
                         16*(hand->t[1]+actorDot(hand->r[1],offset)),
                         16*(hand->t[2]+actorDot(hand->r[2],offset))};
    particlesFlash(flash, yaw, item == ItemShotgun);
}

void playerFireWeapon(const CombatFirearm *attack)
{
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    int floor = collisionFloor(x,z).height;
    if (!attack->beam) shotFlash(sine, cosine, floor);
    CombatFirearm shot = *attack;
    shot.dark = lightingDark();
    if (!optionsCurrent()->autoAim) shot.aimRange = 0;
    CombatPoint impact;
    bool hit = roomCurrent() == SplitHeadArena ? splitHeadShot(&shot, x, z, yaw, &impact) :
                                               enemyShot(&shot, x, z, yaw, &impact);
    if (hit) {
        particlesBlood(impact, shot.blood);
    } else if (!shot.beam) {
        CombatPoint start = {x, floor+shot.muzzleY, z};
        CombatPoint end = {x+((sine*shot.range)>>12), start.y, z+((cosine*shot.range)>>12)};
        if (collisionWallHit(start,end,&impact)) particlesImpact(impact);
    }
}

void playerStopMovement(void) { speed = hurtVelocity = 0; }

enum { StaggerRates = 4, ArenaRates = StaggerRates+2 };
static uint8_t reactionRates[ArenaRates];

static unsigned clipRate(unsigned id)
{
    if (id >= HurtFront && id <= HurtLeft) return reactionRates[id-HurtFront];
    if (id == PushBack || id == PushFront) return reactionRates[StaggerRates+id-PushBack];
    return frameRate[id];
}

static bool readRates(FILE *file, uint8_t *rates, unsigned count)
{
    if (fread(rates, 1, count, file) != count) return false;
    for (unsigned i = 0; i < count; i++) if (!rates[i] || rates[i] > 60) return false;
    return true;
}

bool playerLoadHitReactions(FILE *file)
{
    unsigned count = firstFrame[ChurchCall]-firstFrame[ArenaDeath];
    return readRates(file,reactionRates,StaggerRates) &&
           fread(frames+firstFrame[ArenaDeath],sizeof frames[0],count,file) == count;
}

void playerFallBackward(void)
{
    weaponInterrupt();
    speed = 0;
    hurtDirection = 2048;
    hurtVelocity = 9420;
    clip = FallBackward;
    blendQ12 = frameQ12 = 0;
}

bool playerLoadArenaDamage(FILE *file)
{
    unsigned count = firstFrame[ChurchCall]-firstFrame[ArenaDeath];
    unsigned pushes = frameCount[PushBack]+frameCount[PushFront];
    return readRates(file, reactionRates, ArenaRates) &&
           fread(frames+firstFrame[ArenaDeath], sizeof frames[0], count, file) == count &&
           fread(frames+firstFrame[PushBack], sizeof frames[0], pushes, file) == pushes;
}

static size_t enemyDamageBytes(void)
{
    unsigned damage = firstFrame[ChurchCall]-firstFrame[ArenaDeath];
    unsigned grab = firstFrame[GrabReleaseBack]+frameCount[GrabReleaseBack]-firstFrame[GrabFront];
    return (damage+grab)*sizeof frames[0];
}

uint8_t *playerReadEnemyDamage(FILE *file)
{
    size_t bytes = enemyDamageBytes();
    uint8_t *motion = malloc(StaggerRates+bytes);
    if (motion && readRates(file, motion, StaggerRates) &&
        fread(motion+StaggerRates, 1, bytes, file) == bytes) return motion;
    free(motion);
    return NULL;
}

void playerInstallEnemyDamage(const uint8_t *motion)
{
    size_t damageBytes = (firstFrame[ChurchCall]-firstFrame[ArenaDeath])*sizeof frames[0];
    memcpy(reactionRates, motion, StaggerRates);
    motion += StaggerRates;
    memcpy(frames+firstFrame[ArenaDeath], motion, damageBytes);
    memcpy(frames+firstFrame[GrabFront], motion+damageBytes, enemyDamageBytes()-damageBytes);
}

bool playerLoadChurchAnimation(FILE *file)
{
    return fread(frames+firstFrame[ChurchCall], sizeof frames[0], 71, file) == 71;
}

void playerChurchFrame(unsigned animation, unsigned frame)
{
    clip = animation == 745 ? ChurchListen : animation == 723 ? ChurchStep : ChurchCall;
    frameQ12 = frame;
    blendQ12 = 0;
}

bool playerCombatLocked(void)
{
    return clip == JumpBackward || (clip >= ArenaDeath && clip <= HurtLeft) ||
           (clip >= GrabFront && clip <= PushFront) || clip == Kick || clip == Stomp || clip == FallBackward;
}

bool playerGameOverReady(void)
{
    return (clip == ArenaDeath || clip == ArenaBiteDeath) && playerHealth() <= 0 &&
           frameQ12 == (frameCount[clip]-1)*4096;
}

// Player_UpperBodyUpdate counts logic updates, independent of drawing.
// The base idle loop gives way to a sustained look-around until input.
static unsigned restAnimation(unsigned next, int dt, bool controlled)
{
    // The run state charges once in the movement branch and once
    // again during active run playback. Rest and braking recover twice.
    if (clip == RunForward)
        exhaustion += !blendQ12 && next == RunForward ? dt*2 : dt;
    else
        exhaustion -= next == Idle || stopping() ? dt*2 : dt;
    if (exhaustion < 0) exhaustion = 0;
    if (exhaustion > 35*4096) exhaustion = 35*4096;
    if (controlled || next != Idle) {
        idleTicks = 0;
        return next;
    }
    if (exhaustion >= 10*4096 || playerHealth() < 30*4096) {
        idleTicks = 0;
        return Exhausted;
    }
    if (idleTicks < 300) idleTicks++;
    return idleTicks >= 300 && playerHealth() >= 60*4096 ? RestLook : Idle;
}

static bool tickPlayer(PlayerMoveInput input, PlayerAction action, bool scriptedControl)
{
    if (!ready) return false;
    selfRequested = input.search && optionsCurrent()->selfView;
    cameraSearch = input.search && !selfRequested;
    if (input.quickTurn && clip != QuickTurn) quickTurnRequested = true;
    halfFrame = !halfFrame;
    if (halfFrame) return false;
    tickFraction += 33366 * 4096;
    int dt = tickFraction / 1000000;
    tickFraction %= 1000000;
    playerHealthTick(dt);
    int health = playerHealth();
    // Player_ReceiveDamage discards hits while a scene owns control. A
    // staggering player still takes damage, but the reaction cannot restart.
    bool targetable = health > 0 && !scriptedControl && clip != FallBackward;
    unsigned next = clip;
    int previousYaw = yaw;
    bool wasGrabbed = enemyGrabbed();
    bool playing = frameQ12 < (frameCount[clip]-1)*4096;
    bool finishing = clip == Kick || clip == Stomp;
    bool hurt = !finishing && clip != JumpBackward && playerCombatLocked() && playing;
    bool pushed = clip == PushFront || clip == PushBack;
    if (finish.request) {
        next = finish.request;
        finish.request = 0;
        hurtVelocity = speed = 0;
        quickTurnRequested = false;
    } else if (finishing && playing) {
        finishTick();
    } else if (hurt && pushed) {
        int target = hurtDirection + (clip == PushFront ? 2048 : 0);
        int delta = ((target-yaw+2048)&4095)-2048;
        if (abs(delta) <= 1024) yaw = (yaw+(delta < -64 ? -64 : delta > 64 ? 64 : delta))&4095;
    } else if (hurt && hurtVelocity) {
        int step = (hurtVelocity*dt) >> 12;
        int direction = hurtDirection*8;
        collisionMove(&x,&z,(sinLerp(direction)*step)>>12,(cosLerp(direction)*step)>>12,0);
        if (clip == FallBackward) hurtVelocity = hurtVelocity > 3*dt ? hurtVelocity-3*dt : 0;
        else hurtVelocity = hurtVelocity*3/4;
    } else if (!hurt && !wasGrabbed && health > 0) {
        next = action == PlayerMove ? locomotion(input, dt) : scripted[action];
        // Waypoints supply the position, but the road camera also needs
        // the runner's speed to follow without falling behind.
        if (action == PlayerScriptedRun) {
            moveHeading = yaw;
            speed = mapRunSpeed(roomOverlay(roomCurrent()), x, z);
        }
    }
    CombatContact contact = {0};
    if (roomCurrent() == SplitHeadArena && !arenaIntroActive()) {
        splitHeadTick(x, z, dt);
        if (targetable) contact = splitHeadContact(&x,&z);
    } else if (roomCurrent() != SplitHeadArena) {
        contact = enemyTick(&x,&z,yaw,dt,targetable,input.struggle);
        if (health > 0 && enemyGrabbed()) {
            next = enemyGrabFromBehind() ? GrabBack : GrabFront;
            yaw = enemyGrabFacing(yaw);
            hurtVelocity = speed = 0;
            if (!wasGrabbed) weaponInterrupt();
        } else if (health > 0 && wasGrabbed) {
            next = clip == GrabBack ? GrabReleaseBack : GrabReleaseFront;
        }
    }
    if (health > 0) {
        if (contact.damage > 0 && ((contact.stagger && !hurt) || contact.fatal))
            particlesBlood((CombatPoint){x, collisionFloor(x,z).height-4096, z}, 2);
        if (contact.damage || contact.fatal)
            playerTakeDamage(contact.damage, contact.fatal, roomOverlay(roomCurrent()), gameDifficulty());
        if (playerHealth() <= 0) {
            next = contact.fatal ? ArenaBiteDeath : ArenaDeath;
            hurtVelocity = speed = 0;
            weaponInterrupt();
            if (contact.fatal) arenaPlayDeath();
        } else if (contact.knockdown && !pushed) {
            unsigned direction = (contact.pushYaw-yaw)&4095;
            next = direction >= 1024 && direction < 3072 ? PushFront : PushBack;
            hurtDirection = contact.pushYaw;
            hurtVelocity = speed = 0;
            weaponInterrupt();
        } else if (contact.stagger && !hurt && !pushed && !enemyGrabbed() && !wasGrabbed) {
            static const unsigned clips[] = {HurtBack,HurtLeft,HurtFront,HurtRight};
            next = clips[((contact.pushYaw-yaw+512)&4095) >> 10];
            hurtDirection = contact.pushYaw;
            hurtVelocity = 4096;
            speed = 0;
            weaponInterrupt();
        }
    }
    next = restAnimation(next, dt, scriptedControl || input.struggle || weaponActive());
    if (next != RunForward) {
        runDistance = 0;
        runSteps = 0;
    }
    if (next != JumpBackward) jumpOffset = fallSpeed = 0;
    int yawDelta = ((yaw-previousYaw+2048)&4095)-2048;
    advanceRoadCamera(dt, yawDelta);
    enemySoundTick(x, z, &renderedView, dt);
    if (playerHealth() > 0) radioTick(x, z, &renderedView, lightingInterior());
    else radioSilence();
    if (next != clip) {
        blendFrom = firstFrame[clip] + (frameQ12 >> 12);
        clip = next;
        frameQ12 = 0;
        blendQ12 = 4096;
    }
    if (blendQ12) {
        unsigned advance = dt * (clip == Gesture ? gestureBlend : blendRate[clip]);
        blendQ12 = advance < blendQ12 ? blendQ12-advance : 0;
    } else {
        unsigned previous = frameQ12 >> 12;
        if (clip == Exhausted) {
            // Player_VariableAnimDurationGet preserves fractional health.
            int rate = health < 30*4096 ? 40*4096-health : exhaustion & ~4095;
            frameQ12 += (dt*rate) >> 12;
        } else {
            frameQ12 += clip == Gesture ? dt*gestureRate/10 : dt*clipRate(clip);
        }
        if (clip < Kneel || clip == RestLook || clip == Exhausted ||
            (clip >= RunForward && clip <= StepRight) || clip == GrabFront || clip == GrabBack)
            frameQ12 %= frameCount[clip]*4096;
        else if (frameQ12 >= (frameCount[clip]-1)*4096)
            frameQ12 = (frameCount[clip]-1)*4096;
        // Player_FootstepSfxPlay marks frames 31 and 41, relative to 26.
        unsigned frame = frameQ12 >> 12;
        if (clip == RunForward && runSteps < 5 &&
            ((previous < 5 && frame >= 5) || (previous < 15 && frame >= 15))) runSteps++;
    }
    return true;
}

bool playerTick(int turn, int walk, PlayerAction action)
{
    quickTurnRequested = false;
    return tickPlayer((PlayerMoveInput){.turn = turn, .walk = walk}, action, true);
}

bool playerFreeMove(PlayerMoveInput input)
{
    return tickPlayer(input, PlayerMove, false);
}

void playerScriptedPose(int worldX, int worldZ, int heading)
{
    x = worldX;
    z = worldZ;
    yaw = heading;
}

static void warp(int worldX, int worldZ, int heading)
{
    playerScriptedPose(worldX, worldZ, heading);
    memset(&finish, 0, sizeof finish);
    roadIndex = CameraNoRoad;
    roadCamera.active = false;
    lockerCamera = LockerCameraIdle;
    arrivalRail.active = false;
    cameraSearch = selfRequested = selfAim.active = false;
    cameraEventRate = 0;
    quickTurnRequested = false;
    jumpOffset = fallSpeed = 0;
    speed = 0;
    chancelView = false;
    clip = Idle;
    runDistance = 0;
    runSteps = 0;
    idleTicks = 0;
    frameQ12 = blendQ12 = 0;
}

void playerChurchFinish(CameraPose scene)
{
    int previousHeading = playerRoadHeading();
    warp(82576, 82064, 3320);
    playerResumeSceneCamera(scene, previousHeading, 4096/20, 4096);
}

void playerEnterChurchBell(void)
{
    warp(447283, 176947, 1864);
}

void playerBeginLocker(void)
{
    warp(-243138, 75243, 1024);
}

void playerBeginLockerFall(void)
{
    int heading = fixedAngle(-251494-x, 85196-z) & 4095;
    warp(x, z, heading);
}

void playerFinishLockerCamera(CameraPose scene)
{
    const CameraRoads *roads = selectArrivalRoad();
    if (roadIndex == CameraNoRoad) return;
    const CameraSubject subject = roadSubject(0, 0);
    int previousHeading = roadCamera.idealHeading;
    CameraVector eye = {scene.x, scene.y, scene.z};
    cameraResumeFromScene(&roadCamera, &roads->roads[roadIndex], &subject, scene, eye);
    roadCamera.idealHeading = previousHeading;
    advanceRoadCamera(0, 0);
}

bool playerInLockerBodyTrigger(void)
{
    // MAP1_S03 point 77 is an oriented one-sided trigger in the exit aisle.
    return roomCurrent() == OtherworldLockerRoom && abs(x+245760) <= 4096 &&
           z >= 80691 && z <= 80691+8192;
}

void playerLockerFrame(bool hold, unsigned frame, unsigned blend)
{
    unsigned next = hold ? LockerHold : LockerReach;
    if (clip != next) blendFrom = firstFrame[clip] + (frameQ12 >> 12);
    clip = next;
    frameQ12 = frame;
    blendQ12 = blend;
}

void playerBeginValve(void)
{
    warp(-46899, -53043, 1024);
}

void playerValveFrame(unsigned frame, unsigned blend)
{
    if (clip != ValveClip) blendFrom = firstFrame[clip] + (frameQ12 >> 12);
    clip = ValveClip;
    frameQ12 = frame;
    blendQ12 = blend;
}

void playerWarpForSlot(void)
{
    warp(231424, 79052, 3072);
}

void playerFinishSlot(void)
{
    // playerWarpForSlot cleared motion, but the scripted camera leaves
    // the last automatic heading intact.
    int heading = roadCamera.idealHeading;
    warp(x, z, yaw);
    playerResumeSceneCamera(slotView, heading, 4096/20, 4096);
}

void playerFinishPhone(bool skipped, int previousHeading, CameraPose scene)
{
    warp(skipped ? 83148 : 83294, skipped ? 587776 : 587893, 3072);
    playerResumeSceneCamera(scene, previousHeading, skipped ? 4096/15 : 4096/20, 0);
}

void playerFinishOtherworld(const CameraMotion *scene)
{
    bool skipped = scene == NULL;
    warp(skipped ? -74465 : -74458, skipped ? -254935 : -254955, 3584);
    const CameraRoads *roads = selectArrivalRoad();
    if (roadIndex == CameraNoRoad) return;
    const CameraSubject subject = roadSubject(0, 0);
    // MAP1_S02 keeps the last scene camera on completion and warps on skip.
    if (scene) {
        roadCamera = *scene;
        roadCamera.road = &roads->roads[roadIndex];
        roadCamera.idealHeading = subject.heading+2048;
        roadCamera.exclusionRadius = -1;
    } else {
        tickRoad(roads, &subject, 0);
    }
}

static void warpToLadder(void)
{
    // Both MAP1_S00 callbacks show the same shaft at point 23.
    warp(-230768, -225689, 0);
    clip = ladderAscending ? AscendLadder : DescendLadder;
    ladderHeight = ladderAscending ? -9322 : -9420;
}

bool playerLadderTick(bool skip, RoomId *arrival)
{
    // The original ascent starts with a fade over the current passage view.
    int start = ladderAscending ? LadderAscentMotion : 5;
    int fadeOut = ladderAscending ? 259 : 216;
    int end = ladderAscending ? 310 : 264;
    if (++ladderAge >= end || (skip && ladderAge > start)) {
        ladderAge = -1;
        if (ladderAscending) {
            *arrival = ladderTower;
        } else {
            bool north = ladderTower == FarClockTower;
            warp(-245760, north ? -230604 : -260915, north ? 2048 : 0);
            // The shaft's automatic heading precedes the authored shot.
            playerResumeSceneCamera(ladderDescentView, 2048+136, 4096/30, 0);
        }
        setBrightness(1, -16);
        return true;
    }
    if (ladderAscending && ladderAge < start) {
        setBrightness(1, -16 * limitToRoad(ladderAge, 0, LadderRevealVBlanks) / LadderRevealVBlanks);
        return false;
    }
    if (ladderAscending && ladderAge == start) warpToLadder();

    int motion = ladderAge - start;
    // The PS1 updates the climb and clip on alternating VBlanks.
    bool moved = motion >= 0 && !(motion & 1);
    if (moved) {
        unsigned steps = (unsigned)motion/2+1;
        int distance = steps*4021/100;
        ladderHeight = ladderAscending ? -9322-distance : -9420+distance;
        frameQ12 = steps*136*frameRate[clip] % (frameCount[clip]*4096);
    }
    int darkness = 0;
    if (ladderAge < start + LadderRevealVBlanks)
        darkness = 16 * (start + LadderRevealVBlanks - ladderAge) / LadderRevealVBlanks;
    else if (ladderAge > fadeOut)
        darkness = 16 * (ladderAge-fadeOut) / (end-fadeOut);
    setBrightness(1, -limitToRoad(darkness, 0, 16));
    return moved;
}

void playerWarpForMedal(void)
{
    warp(-100*4096, 82329, 3840);
}

void playerWarpForPour(void)
{
    warp(-242483, 405094, 0);
}

struct StairExit {
    RoomId from, to;
    int triggerX, triggerZ, halfWidth, halfDepth;
    int arrivalX, arrivalZ, arrivalYaw;
};

// TouchAabb stair exits use their destination map point as the arrival
// pose. MAP1_S00 points 80 and 86 connect the basement flight.
static const StairExit stairExits[] = {
    {EastCorridor, FirstFloor, -184320, 174899, 6144, 6144, 454656, 188006, 3072},
    {FirstFloor, EastCorridor, 462848, 188006, 6144, 6144, -192512, 174899, 3072},
    {FirstFloor, BasementStair, 462848, 174489, 6144, 6144, 237568, -77824, 3072},
    {BasementStair, FirstFloor, 245760, -77824, 6144, 6144, 454656, 174489, 3072},
    // MAP1_S00 and MAP1_S01 both use point 81 for the west flight.
    {SchoolWestHall, SchoolUpperWestHall, 229376, 303104, 6144, 6144, -413696, 316620, 1024},
    {SchoolUpperWestHall, SchoolWestHall, -421888, 316620, 6144, 6144, 237568, 303104, 1024},
    // MAP1_S02 point 93 ascends to MAP1_S03. Point 70 descends.
    {OtherworldEastLanding, OtherworldUpperEastHall, 462848, 188006, 6144, 6144, -192512, 174899, 3072},
    {OtherworldUpperEastHall, OtherworldEastLanding, -184320, 174899, 6144, 6144, 454656, 188006, 3072},
    // MAP1_S02 points 94 and 100 connect the two lower flights.
    {OtherworldEastLanding, OtherworldBasementStair, 462848, 174489, 6144, 6144, 237568, -77824, 3072},
    {OtherworldBasementStair, OtherworldEastLanding, 245760, -77824, 6144, 6144, 454656, 174489, 3072},
    // MAP1_S02 point 95 ascends to MAP1_S03. Point 71 returns below it.
    {OtherworldWestHall, OtherworldUpperWestHall, 229376, 303104, 6144, 6144, -413696, 316620, 1024},
    {OtherworldUpperWestHall, OtherworldWestHall, -421888, 316620, 6144, 6144, 237568, 303104, 1024},
    // MAP1_S03 points 72 and 7 connect the second floor to the roof flight.
    {OtherworldUpperWestHall, RoofStairs, -421888, 303104, 6144, 6144, -249856, -70451, 1024},
    {RoofStairs, OtherworldUpperWestHall, -258048, -70451, 6144, 6144, -413696, 303104, 1024}
};

void playerEnterRoom(RoomId from, RoomExit exit)
{
    RoomId to = roomCurrent();
    if (from == SplitHeadArena && to == BoilerRoom) {
        warp(87859, -62504, 2048);
        return;
    }
    if (to == SplitHeadArena) {
        // MAP1_S02 overlay exit, MAP1_S05 arrival point 18.
        warp(80773, -94617, 0);
        hurtVelocity = 0;
        startArrivalCamera(CameraArrivalWarp);
        return;
    }
    if (to == OtherworldCourtyard && from == FarClockTower) {
        warp(-54556, -278859, 3584);
        return;
    }
    if (to == ClockTower || to == FarClockTower) {
        // MAP1_S00 points 19–21, with the inward offset from SysState_LoadRoom.
        bool southAscent = from == TowerPassage && to == ClockTower;
        warp(to == ClockTower ? -409600 : -573440, southAscent ? -247398 : -244121,
             southAscent ? 0 : 2048);
        startArrivalCamera(CameraArrivalWarp);
        return;
    }
    if (to == TowerPassage) {
        ladderTower = from;
        ladderAscending = false;
        ladderAge = 0;
        warpToLadder();
        return;
    }
    const Door *d = exit.arrival;
    const StairExit *stairs = exit.stairs;
    if (stairs) {
        warp(stairs->arrivalX, stairs->arrivalZ, stairs->arrivalYaw);
        startArrivalCamera(CameraArrivalWarp);
        return;
    }
    if (!d) return;
    RoomArrival arrival = roomDoorSpawn(from, d, x, z);
    warp(arrival.x, arrival.z, arrival.heading);
    startArrivalCamera(arrival.camera);
}

bool playerSelectRoom(RoomId from)
{
    RoomId room = roomCurrent();
    ladderAge = -1;
    if (room == SchoolStreet && from == SchoolStreet) {
        warp(-746152, -597597, 1024);
        return startArrivalCamera(CameraArrivalWarp);
    }
    if (room == BoilerRoom && from == SplitHeadArena) {
        playerEnterRoom(from, (RoomExit){.room = room});
        return true;
    }
    switch (room) {
    case MusicRoom:
        warp(-409605, 81765, 1024);
        return startArrivalCamera(CameraArrivalWarp);
    case SplitHeadArena:
        playerEnterRoom(from, (RoomExit){.room = room});
        return true;
    case TowerPassage:
        warp(-245760, -260915, 0);
        return startArrivalCamera(CameraArrivalWarp);
    default:
        break;
    }
    RoomExit exit = {.room = room};
    for (unsigned i = 0; i < sizeof stairExits/sizeof stairExits[0]; i++) {
        if (stairExits[i].from == from && stairExits[i].to == room) {
            exit.stairs = &stairExits[i];
            break;
        }
    }
    if (!exit.stairs) {
        for (unsigned i = 0; i < roomDoorCount; i++) {
            if (roomDoor(i)->room != from || roomDoorArrival(i)->room != room) continue;
            exit.arrival = roomDoorArrival(i);
            break;
        }
    }
    if (!exit.stairs && !exit.arrival && room != ClockTower && room != FarClockTower)
        return false;
    playerEnterRoom(from, exit);
    return true;
}

static bool facingEdge(int edgeX, int edgeZ, int halfWidth, int nx, int nz);

RoomExit playerDestination(bool action)
{
    RoomId room = roomCurrent();
    for (unsigned i = 0; i < sizeof stairExits/sizeof stairExits[0]; i++) {
        const StairExit *exit = &stairExits[i];
        if (exit->from == room && abs(x - exit->triggerX) <= exit->halfWidth &&
            abs(z - exit->triggerZ) <= exit->halfDepth)
            return (RoomExit){.room = exit->to, .stairs = exit};
    }
    if (!action) return (RoomExit){.room = room};
    // MAP1_S00 points 19 and 21 face opposite ways inside the towers.
    if ((room == ClockTower && facingEdge(-409600, -249036, 2048, 0, -1)) ||
        (room == FarClockTower && facingEdge(-573440, -242483, 2048, 0, 1)))
        return (RoomExit){.room = TowerPassage};
    if (room == FarClockTower && facingEdge(-573440, -249036, 1536, 0, -1))
        return (RoomExit){.room = OtherworldCourtyard, .soundPair = RoomSoundTower};
    for (unsigned i = 0; i < roomDoorCount; i++) {
        const Door *d = roomDoor(i);
        if (d->room != room || !roomDoorAvailable(d)) continue;
        if (facingEdge(d->x, d->z, d->halfWidth, -d->nx, -d->nz))
            return (RoomExit){.room = d->other, .source = d, .arrival = roomDoorArrival(i), .soundPair = roomDoorSound(i)};
    }
    return (RoomExit){.room = room};
}

static bool facingEdge(int edgeX, int edgeZ, int halfWidth, int nx, int nz)
{
    // Event_CollideObbFacingCheck intersects a half-metre facing ray
    // with an axis-aligned interaction edge.
    int dx = edgeX - x, dz = edgeZ - z;
    int rayX = sinLerp(yaw*8)/2, rayZ = cosLerp(yaw*8)/2;
    int reach = rayX*nx + rayZ*nz, distance = dx*nx + dz*nz;
    if (reach <= 0 || distance < 0 || distance > reach)
        return false;
    int along = rayZ*dx - dz*rayX;
    return abs(along) <= halfWidth * reach;
}

bool playerFacingMapEdge(int edgeX, int edgeZ, unsigned axis, unsigned width)
{
    // The cardinal map-point heading faces into the room.
    static const int8_t nx[] = {0, -1, 0, 1}, nz[] = {-1, 0, 1, 0};
    int halfWidth = 256*width;
    if (abs(edgeX-x) > halfWidth+2048 || abs(edgeZ-z) > halfWidth+2048)
        return false;
    return facingEdge(edgeX, edgeZ, halfWidth, nx[axis], nz[axis]);
}

bool playerStartAscent(void)
{
    if (roomCurrent() != TowerPassage || !ladderAscentReady) return false;
    // MAP1_S00 points 16 and 17 face the south and north passage ladders.
    if (facingEdge(-245760, -262144, 1536, 0, -1))
        ladderTower = ClockTower;
    else if (facingEdge(-245760, -229376, 1536, 0, 1))
        ladderTower = FarClockTower;
    else
        return false;
    ladderAscending = true;
    ladderAge = 0;
    return true;
}

bool playerOnBoilerLift(void)
{
    // MAP1_S02 point 41 spans six quarter-metres on each side.
    return roomCurrent() == OtherworldBoilerRoom && boilerGateOpened() &&
           abs(x-222003) <= 6144 && abs(z+245760) <= 6144;
}

bool playerFacingChurchItems(void)
{
    // MAP2_S01 point 1 uses a north-facing half-metre ray at the altar.
    return roomCurrent() == BalkanChurch && facingEdge(81305, 97894, 1024, 0, 1);
}

bool playerFacingChemical(void)
{
    // MAP1_S01 point 13 faces west across a 0.75-metre shelf segment.
    return facingEdge(-413696, 411238, 1536, -1, 0);
}

bool playerFacingCard(void)
{
    // MAP1_S02 points 29 and 30 approach the corner of the same desk.
    return facingEdge(569344, 406732, 1024, 1, 0) ||
           facingEdge(570572, 405504, 1024, 0, 1);
}

bool playerFacingRubberBall(void)
{
    // MAP1_S02 points 33 and 34 sit on adjacent edges of the same pile.
    static const struct { int x, z, angle, width; } points[] = {
        {410419, 413286, 115*16, 1536}, {409190, 414105, 179*16, 2048}
    };
    int rx = sinLerp(yaw*8)/2, rz = cosLerp(yaw*8)/2;
    for (unsigned i = 0; i < sizeof points/sizeof points[0]; i++) {
        int dx = points[i].x-x, dz = points[i].z-z;
        if (abs(dx) > 4096 || abs(dz) > 4096) continue;
        int nx = -sinLerp(points[i].angle*8), nz = -cosLerp(points[i].angle*8);
        int reach = rx*nx + rz*nz;
        int distance = dx*nx + dz*nz;
        if (reach > 0 && distance >= 0 && distance <= reach &&
            (int64_t)abs(rx*dz-dx*rz)*4096 <= (int64_t)points[i].width*reach)
            return true;
    }
    return false;
}

bool playerFacingScatteredCards(void)
{
    return facingEdge(569344, 407961, 2304, 1, 0) ||
           facingEdge(571801, 405504, 2304, 0, 1);
}

TowerPoint playerFacingTower(void)
{
    if (!(roomFeatures(roomCurrent()) & RoomFeatureTower)) return NoTowerPoint;
    // MAP1_S00 points 13–15. A half-metre ray intersects the oriented
    // segment, from the same side as Event_CollideObbFacingCheck.
    static const struct { int x, z, nx, nz, halfWidth; } points[] = {
        {-53657, -279756, -2896, 2896, 2048},
        {-49971, -277299, 0, 4096, 1536},
        {-56115, -283033, -4096, 0, 1536}
    };
    int rx = sinLerp(yaw*8)/2, rz = cosLerp(yaw*8)/2;
    for (unsigned i = 0; i < sizeof points/sizeof points[0]; i++) {
        int dx = points[i].x-x, dz = points[i].z-z;
        if (abs(dx) > 4096 || abs(dz) > 4096) continue;
        int distance = -dx*points[i].nx - dz*points[i].nz;
        int reach = -rx*points[i].nx - rz*points[i].nz;
        if (reach > 0 && distance >= 0 && distance <= reach &&
            (int64_t)abs(rx*dz-dx*rz)*4096 <= (int64_t)points[i].halfWidth*reach)
            return TowerDoor+i;
    }
    return NoTowerPoint;
}

void playerSavePose(GameState *point)
{
    point->room = roomCurrent();
    point->x = x;
    point->z = z;
    point->yaw = yaw;
    playerHealthSave(point);
}

void playerRestorePose(const GameState *point)
{
    warp(point->x, point->z, point->yaw);
    startArrivalCamera(CameraArrivalWarp);
}

static bool matchHeld;

void playerHoldMatch(bool held) { matchHeld = held; }

void playerStart(const GameState *point)
{
    matchHeld = false;
    playerHealthRestore(point);
    exhaustion = 0;
    hurtVelocity = 0;
    playerRestorePose(point);
}

bool playerFacingPoint(int worldX, int worldZ)
{
    // Event_CollideFacingCheck puts the origin of the 0.8-metre sector
    // one eighth of a metre behind Harry.
    int sx = sinLerp(yaw*8), sz = cosLerp(yaw*8);
    int dx = worldX - x + sx/8, dz = worldZ - z + sz/8;
    if (abs(dx) > 3276 || abs(dz) > 3276 || dx*dx+dz*dz > 3276*3276)
        return false;
    int along = dx*sx + dz*sz;
    // tan(30 degrees) in Q12. The cross product is the lateral component.
    return along > 0 && abs(dx*sz-dz*sx) <= (int)(((int64_t)along*2365) >> 12);
}

static int setCameraPoseUp(const CameraPose *view, int origin, int originZ, CameraVector up)
{
    renderedView = *view;
    particlesCamera(view);
    int height = -view->y/2;
    gluLookAtf32((view->x-origin)/2, height, (originZ-view->z)/2,
                 (view->watchX-origin)/2, -view->watchY/2,
                 (originZ-view->watchZ)/2, up.x, up.y, up.z);
    return height;
}

static int setCameraPose(const CameraPose *view, int origin, int originZ)
{
    CameraVector up = {0, 4096, 0};
    int dx = view->watchX - view->x, dz = view->watchZ - view->z;
    int vertical = view->watchY - view->y;
    int horizontal = abs(dx) > abs(dz) ? abs(dx) : abs(dz);
    if (abs(vertical)/16 > horizontal) {
        // A near-vertical forward vector loses precision in the cross
        // product with world up. Its horizontal projection keeps the roll.
        int sign = vertical > 0 ? 4096 : -4096;
        up = horizontal ? (CameraVector){(int64_t)sign*dx/horizontal, 0, -(int64_t)sign*dz/horizontal}
                        : (CameraVector){0, 0, 4096};
    }
    return setCameraPoseUp(view, origin, originZ, up);
}

unsigned playerRoadLight(void) { return roadCamera.road ? roadCamera.road->mode & 15 : 0; }
bool playerDoorCameraActive(void) { return arrivalRail.active; }
int playerCameraEventProjection(void) { return cameraEventProjection(cameraEventRate); }

bool playerLoadCameraRoads(FILE *file)
{
    // Loaded once at boot. Floors and story variants often use identical roads.
    // Keep a single immutable copy per distinct set for the life of the game.
    for (unsigned i = 0; i < roomIdLimit; i++) {
        const RoomDescription *info = roomDescription(i);
        if (!info) continue;
        unsigned variants = info->restored ? 2 : 1;
        for (unsigned j = 0; j < variants; j++) {
            MapOverlay map = j ? info->restored->overlay : info->overlay;
            if (map >= MapOverlayCount) return false;
            if (roadsByMap[map]) continue;
            CameraRoads *roads = malloc(sizeof *roads);
            if (!roads || fseek(file, 0, SEEK_SET) || !cameraLoadRoads(file, map, roads)) {
                free(roads);
                return false;
            }
            roadsByMap[map] = roads;
            for (unsigned k = 0; k < MapOverlayCount; k++) {
                if (k == map) continue;
                const CameraRoads *other = roadsByMap[k];
                if (other && other->count == roads->count &&
                    !memcmp(other->roads, roads->roads, roads->count*sizeof roads->roads[0])) {
                    roadsByMap[map] = other;
                    free(roads);
                    break;
                }
            }
        }
    }
    return true;
}

int playerSetCamera(void)
{
    RoomId room = roomCurrent();
    RoomOrigin roomOffset = roomOrigin();
    int origin = roomOffset.x, originZ = roomOffset.z;
    if (cinematicOwnsCamera()) {
        CameraPose view = cinematicView();
        return setCameraPose(&view, origin, originZ);
    }
    if (mapProjection) return setCameraPose(&mapView, origin, originZ);
    CameraPose bell;
    if (churchBellView(&bell)) return setCameraPose(&bell, origin, originZ);
    if (slotActive()) return setCameraPose(&slotView, origin, originZ);
    CameraPose phone;
    if (phoneView(&phone)) return setCameraPose(&phone, origin, originZ);
    CameraPose valve;
    if (roofValveView(&valve)) return setCameraPose(&valve, origin, originZ);
    if (shotgunStallView(&valve)) return setCameraPose(&valve, origin, originZ);
    if (room == BalkanChurch && chancelView)
        return setCameraPose(&chancelCamera, origin, originZ);
    if (room == SplitHeadArena && arenaIntroActive())
        return setCameraPose(&arenaIntroView, origin, originZ);
    CameraPose locker;
    if (lockerView(&locker) || lockerBodyView(&locker))
        return setCameraPose(&locker, origin, originZ);
    if (room == TowerPassage && onLadder())
        return setCameraPose(ladderAscending ? &ladderAscentView : &ladderDescentView, origin, originZ);
    CameraPose pour;
    if (statueView(&pour)) return setCameraPose(&pour, origin, originZ);
    if (roadCamera.active && roadCamera.aim.active) {
        const CameraAim *aim = selfAim.active ? &selfAim : &roadCamera.aim;
        CameraPose view = cameraAimView(selfAim.active ? selfEye : roadCamera.eye, aim);
        if (aim->roll) {
            int sine = sinLerp(aim->roll*8), cosine = cosLerp(aim->roll*8);
            int heading = aim->yaw*8, pitch = aim->pitch*8;
            int tilt = (cosine*sinLerp(pitch))>>12;
            CameraVector up = {(sine*cosLerp(heading)-tilt*sinLerp(heading))>>12,
                               (cosine*cosLerp(pitch))>>12,
                               (sine*sinLerp(heading)+tilt*cosLerp(heading))>>12};
            return setCameraPoseUp(&view, origin, originZ, up);
        }
        return setCameraPose(&view, origin, originZ);
    }
    const CameraSubject subject = roadSubject(0, 0);
    CameraPose view = cameraInitialView(&subject);
    return setCameraPose(&view, origin, originZ);
}

static ActorFrame sceneMotion;
static int sceneHeight;

void playerSceneMotion(ActorFrame motion, int height)
{
    sceneMotion = motion;
    sceneHeight = height;
}

static void buildPlayerPose(ActorMatrix *pose, unsigned count, const ActorMatrix *root)
{
    unsigned index = frameQ12 >> 12;
    int alpha = frameQ12 & 4095;
    const int8_t *a = frames[firstFrame[clip]+index];
    const int8_t *b = frames[firstFrame[clip]+(index+1)%frameCount[clip]];
    if (blendQ12) {
        a = frames[blendFrom];
        b = frames[firstFrame[clip]+(clip == ValveClip ? index : 0)];
        alpha = 4096-blendQ12;
    }
    WeaponPose weapon = weaponPose();
    const ActorRig rig = {bones, count, 3, 2, 255};
    if (sceneMotion.first) {
        actorBuildPoseFrom(pose, &rig, sceneMotion, NULL, root);
        return;
    }
    if (weaponLocksMovement()) {
        actorBuildPoseFrom(pose, &rig, (ActorFrame){weapon.first, weapon.next, weapon.fraction}, NULL, root);
        return;
    }
    ItemId equipped = weaponEquipped();
    bool twoHanded = equipped == ItemHuntingRifle || equipped == ItemChainsaw || equipped == ItemRockDrill;
    unsigned lastBone = twoHanded ? 17 : 10;
    // Player_Control, right upper arm, forearm and hand. Columns of
    // Ry Rx Rz in Q12 for (x,y,z) = (720,-100,0), (256,-350,-160), (0,0,150).
    static const ActorRotation raisedArm[] = {
        {8, {{4048,0,626}, {-559,1842,3616}, {-281,-3659,1820}}},
        {9, {{3609,-919,1705}, {78,3671,1816}, {-1936,-1567,3252}}},
        {10, {{3988,934,0}, {-934,3988,0}, {0,0,4096}}},
        {0}
    };
    bool raise = matchHeld && clip != Gesture && !weapon.weight;
    ActorPoseLayer layer = {{weapon.first, weapon.next, weapon.fraction}, lastBone, weapon.weight,
                            raise ? raisedArm : NULL};
    actorBuildPoseFrom(pose, &rig, (ActorFrame){a,b,alpha}, weapon.weight || raise ? &layer : NULL, root);
}

int playerValveHandAngle(void)
{
    // MAP1_S03 transforms this point on Harry's right hand for the valve pivot.
    static const int16_t grip[] = {9, 4, 28};
    ActorMatrix world[18];
    buildPlayerPose(world, 18, NULL);
    const ActorMatrix *hand = &world[10];
    int y = (hand->t[1]+actorDot(hand->r[1], grip))*16;
    int forward = hand->t[0]+actorDot(hand->r[0], grip);
    return fixedAngle(y+2867, z-forward*16+52920);
}

typedef struct {
    uint32_t xy;
    int32_t z;
} PackedPosition;

static void attachToHand(const ActorMatrix *hand)
{
    const int16_t (*r)[3] = hand->r;
    m4x3 transform = {.m = {
         r[0][0], -r[1][0], -r[2][0],
        -r[0][1],  r[1][1],  r[2][1],
        -r[0][2],  r[1][2],  r[2][2],
         hand->t[0]*8, -hand->t[1]*8, -hand->t[2]*8
    }};
    glMultMatrix4x3(&transform);
}

static CombatBeam playerBeam(const CombatFirearm *source, const ActorMatrix *hand, int height)
{
    // Particle_HyperBlasterBeamDraw starts at the animated right hand in Q8.
    static const int16_t offset[3] = {0,-39,87};
    int bx = hand->t[0]+actorDot(hand->r[0],offset);
    int by = hand->t[1]+actorDot(hand->r[1],offset);
    int bz = hand->t[2]+actorDot(hand->r[2],offset);
    int c = cosLerp(yaw*8), s = sinLerp(yaw*8);
    CombatPoint from = {x+((c*bx+s*bz)>>8), height+by*16, z+((c*bz-s*bx)>>8)};
    CombatFirearm shot = *source;
    if (!optionsCurrent()->autoAim) shot.aimRange = 0;
    CombatCylinder target;
    bool vulnerable;
    bool found = roomCurrent() == SplitHeadArena ? splitHeadShotTarget(&shot,x,z,&target,&vulnerable) :
                                                 enemyShotTarget(&shot,(CombatPoint){x,height,z},yaw,&target);
    CombatBeam beam = combatTraceBeam(&shot,from,yaw,found ? &target : NULL);
    CombatPoint wall;
    if (collisionWallHit(from,beam.to,&wall)) {
        beam.to = wall;
        beam.hit = true;
    }
    return beam;
}

ARM_CODE bool playerDraw(unsigned firstPalette, unsigned fog, Flashlight *lamp, CombatBeam *beam, PropGlow *glow,
                         unsigned receiverTexture, unsigned receiverPalette, bool visible)
{
    ActorMatrix world[18];
    static PackedPosition positions[384];
    buildPlayerPose(world, 18, NULL);
    for (unsigned i = 0; i < vertexCount; i++) {
        const ActorVertex *v = &vertices[i];
        const ActorMatrix *m = &world[v->bone];
        // Pack once per transformed vertex, before the indexed corners reuse it.
        uint16_t px = (m->t[0] + actorDot(m->r[0], v->xyz)) * 8;
        uint16_t py = (m->t[1] + actorDot(m->r[1], v->xyz)) * -8;
        int16_t pz = (m->t[2] + actorDot(m->r[2], v->xyz)) * -8;
        positions[i].xy = px | ((uint32_t)py << 16);
        positions[i].z = pz;
    }

    // PS1 bone coordinates are in Q8. Convert root pose to room-local DS units.
    RoomOrigin origin = roomOrigin();
    int height = sceneMotion.first ? sceneHeight : onLadder() ? ladderHeight :
                 collisionFloor(x, z).height + jumpOffset + arenaLiftDepth();
    if (lamp) {
        // Game_FlashlightAttribsSet attaches the light origin to the torso
        // and aims it from Harry's root heading, pitched down 15 degrees.
        static const int16_t offset[] = {-21, -72, 30};
        const ActorMatrix *torso = &world[1];
        int bx = torso->t[0] + actorDot(torso->r[0], offset);
        int bz = torso->t[2] + actorDot(torso->r[2], offset);
        int c = cosLerp(yaw*8), s = sinLerp(yaw*8);
        int pitch = cosLerp(170*8);
        *lamp = (Flashlight){
            .x = (x >> 4)-(origin.x >> 4)+((c*bx+s*bz) >> 12),
            .y = (height >> 4)+torso->t[1]+actorDot(torso->r[1], offset),
            .z = (z >> 4)-(origin.z >> 4)+((c*bz-s*bx) >> 12),
            .dx = (s*pitch) >> 12, .dy = sinLerp(170*8), .dz = (c*pitch) >> 12
        };
    }
    const CombatFirearm *blaster = weaponBeam();
    if (blaster && visible && !receiverTexture) *beam = playerBeam(blaster,&world[10],height);
    if (!visible || selfAim.active) return false;
    if (matchHeld) {
        // USA func_8003E740 attaches FLAME.TIM to the right hand in Q8.
        static const int16_t tip[] = {1,-7,33};
        const ActorMatrix *hand = &world[10];
        int bx = hand->t[0]+actorDot(hand->r[0],tip);
        int bz = hand->t[2]+actorDot(hand->r[2],tip);
        int c = cosLerp(yaw*8), s = sinLerp(yaw*8);
        *glow = (PropGlow){(x>>4)+((c*bx+s*bz)>>12),
                           (height>>4)+hand->t[1]+actorDot(hand->r[1],tip),
                           (z>>4)+((c*bz-s*bx)>>12), 51*16, true};
    }
    glColor(lightingActorColor(lamp, (x-origin.x)>>4, (height>>4)+world[1].t[1],
                               (z-origin.z)>>4, yaw));
    glPushMatrix();
    glTranslatef32(((x >> 4)-(origin.x >> 4))*8, -height/2,
                   ((origin.z >> 4)-(z >> 4))*8);
    glRotateYi(-yaw*8);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    const ActorCorner *c = corners;
    bool armed = !receiverTexture && weaponVisible();
    for (unsigned i = 0; i < batchCount; i++) {
        const ActorBatch *b = &batches[i];
        if (armed && (b->palette & RightHandBatch)) {
            c += b->count;
            continue;
        }
        GFX_PAL_FORMAT = 2*(firstPalette + (b->palette & ~RightHandBatch));
        glBegin(b->sides == 3 ? GL_TRIANGLES : GL_QUADS);
        unsigned count = b->count/2;
        for (unsigned j = 0; j < count; j++, c += 2) {
            VertexPair *pair = &pairs[j];
            pair->commands = FIFO_COMMAND_PACK(FIFO_TEX_COORD, FIFO_VERTEX16, FIFO_TEX_COORD, FIFO_VERTEX16);
            for (unsigned k = 0; k < 2; k++) {
                const PackedPosition *v = &positions[c[k].vertex];
                pair->parameters[k][0] = ((uint32_t)c[k].v << 20) | ((uint32_t)c[k].u << 4);
                pair->parameters[k][1] = v->xy;
                pair->parameters[k][2] = v->z;
            }
        }
        if (count) {
            unsigned bytes = count*sizeof(*pairs);
            DC_FlushRange(pairs, bytes);
            while (dmaBusy(0)) {}
            dmaSetParams(0, pairs, (void *)&GFX_FIFO, DMA_FIFO | (bytes/sizeof(uint32_t)));
            while (dmaBusy(0)) {}
        }
        if (b->count & 1) {
            const PackedPosition *v = &positions[c->vertex];
            glTexCoord2t16(c->u << 4, c->v << 4);
            GFX_VERTEX16 = v->xy;
            GFX_VERTEX16 = v->z;
            c++;
        }
        glEnd();
    }
    if (receiverTexture) {
        // WorldGfx_HeldItemDraw attaches the receiver to HarryBone_LeftHand.
        attachToHand(&world[6]);
        phoneDrawReceiver(receiverTexture, receiverPalette, fog);
    } else if (armed) {
        attachToHand(&world[10]);
        weaponDraw(firstPalette, fog);
    }
    glPopMatrix(1);
    return true;
}
