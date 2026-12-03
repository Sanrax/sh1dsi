// SPDX-License-Identifier: GPL-3.0-only
// Animation interpolation adapted from Anim_BonesUpdate.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include "player.h"
#include "actor.h"
#include "collision.h"
#include "room.h"
#include "statue.h"
#include "otherworld.h"
#include "boiler_return.h"
#include "church_bell.h"
#include "dahlia.h"
#include "pickup.h"
#include "phone.h"
#include "locker_body.h"
#include "boiler_gate.h"
#include "shotgun_stall.h"
#include "firearm.h"
#include "arena.h"
#include "room_picker.h"
#include "split_head.h"
#include "enemy.h"
#include "valve.h"
#include <math.h>

typedef struct {
    uint32_t commands;
    uint32_t parameters[2][3];
} VertexPair;
enum { RightHandBatch = 128 };

static ActorBone bones[18];
enum { Idle, TurnLeft, TurnRight, WalkForward, WalkBackward, Kneel, Rise, Pour,
       DescendLadder, AscendLadder, LookAround, SlotInsert, PhoneReach, PhoneHang, DrainKneel, DrainRise,
       ValveClip, LockerReach, LockerHold, ShotgunReach, ShotgunRise, BoilerDescent,
       ArenaDeath, ArenaBiteDeath, HurtFront, HurtBack, HurtRight, HurtLeft,
       ChurchCall, ChurchStep, ChurchListen, RunForward, StepLeft, StepRight, QuickTurn,
       GrabFront, GrabBack, GrabReleaseFront, GrabReleaseBack };
static const unsigned firstFrame[] = {0, 40, 53, 66, 89, 113, 128, 140, 189, 226, 263, 310, 331, 380, 409, 424, 436,
                                      436+ValveFrames, 448+ValveFrames, 456+ValveFrames, 471+ValveFrames, 483+ValveFrames,
                                      540+ValveFrames, 540+ValveFrames, 576+ValveFrames, 591+ValveFrames,
                                      606+ValveFrames, 619+ValveFrames,
                                      632+ValveFrames, 677+ValveFrames, 699+ValveFrames, 703+ValveFrames,
                                      723+ValveFrames, 748+ValveFrames, 773+ValveFrames,
                                      785+ValveFrames, 803+ValveFrames, 821+ValveFrames, 839+ValveFrames};
static const unsigned frameCount[] = {40, 13, 13, 23, 24, 15, 12, 49, 37, 37, 47, 21, 49, 29, 15, 12,
                                      ValveFrames, 12, 8, 15, 12, 57, 36, 11, 15, 15, 13, 13, 45, 22, 4,
                                      20, 25, 25, 12, 18, 18, 18, 18};
static const unsigned frameRate[] = {10, 15, 15, 22, 23, 15, 15, 15, 18, 18, 9, [DrainKneel] = 15, [DrainRise] = 15,
                                    [ShotgunReach] = 15, [ShotgunRise] = 15, [BoilerDescent] = 20,
                                    [ArenaDeath] = 10, [ArenaBiteDeath] = 3,
                                    [HurtFront] = 25, [HurtBack] = 25, [HurtRight] = 20, [HurtLeft] = 20,
                                    [RunForward] = 30, [StepLeft] = 30, [StepRight] = 30, [QuickTurn] = 28,
                                    [GrabFront] = 18, [GrabBack] = 18, [GrabReleaseFront] = 18, [GrabReleaseBack] = 18};
static const unsigned blendRate[] = {5, 50, 50, 50, 20, 10, 10, 10, 10, 10, 10, [DrainKneel] = 10, [DrainRise] = 10,
                                    [ShotgunReach] = 10, [ShotgunRise] = 10, [BoilerDescent] = 10,
                                    [ArenaDeath] = 10, [ArenaBiteDeath] = 1,
                                    [HurtFront] = 10, [HurtBack] = 10, [HurtRight] = 10, [HurtLeft] = 10,
                                    [RunForward] = 20, [StepLeft] = 50, [StepRight] = 50, [QuickTurn] = 50,
                                    [GrabFront] = 8, [GrabBack] = 8, [GrabReleaseFront] = 8, [GrabReleaseBack] = 8};
static int8_t frames[857+ValveFrames][156];
static const unsigned scripted[] = {
    [PlayerKneel] = Kneel, [PlayerRise] = Rise, [PlayerPour] = Pour,
    [PlayerLookAround] = LookAround, [PlayerScriptedWalk] = WalkForward,
    [PlayerScriptedTurnLeft] = TurnLeft, [PlayerScriptedTurnRight] = TurnRight,
    [PlayerDrainKneel] = DrainKneel, [PlayerDrainRise] = DrainRise,
    [PlayerShotgunReach] = ShotgunReach, [PlayerShotgunRise] = ShotgunRise,
    [PlayerBoilerDescent] = BoilerDescent
};
static int ladderAge = -1;
static int ladderHeight;
static SchoolRoom ladderTower;
static bool ladderAscending, ladderAscentReady;
enum { LadderAscentMotion = 51 };
static ActorVertex vertices[384];
static ActorCorner corners[1500];
static ActorBatch batches[30];
static VertexPair *pairs;
static uint16_t vertexCount, batchCount;
static unsigned clip, frameQ12, blendQ12, blendFrom, tickFraction;
static int x = -409605, z = 81765, yaw = 1024;
enum { MusicRoomChaseRoad = 37, MusicRoomEffectRoad = 38 };
static CameraRoads cameraRoads[MapOverlayCount];
static int roadIndex = CameraNoRoad;
static int sampledRoadX, sampledRoadZ, sampledRoadHeading;
static bool sampledNearEnemy;
static MapOverlay cameraOverlay;
static bool cameraSearch;
static CameraMotion roadCamera;
static CameraDoorRail arrivalRail;
static CameraAim arenaAim;
static int harryHealth = MaxPlayerHealth, healthSaturation, hurtVelocity, hurtDirection;
static int speed, moveHeading;
static unsigned roomVersion;
static bool ready, halfFrame, runReady, extraMoves, quickTurnRequested;
static int quickTurnTarget;

static int roadEyeX, roadEyeZ, entryX, entryZ, entryYaw;
static CameraPose renderedView;
static bool followingRoad, doorRail, throughDoor, roomEntry;
static bool chancelView;
typedef struct {
    SchoolRoom room, from;
    CameraPose camera;
    int doorZ; // Select the entry when two doors connect the same rooms.
} DoorView;
// Measured views at the door and stair arrivals.
static const DoorView doorViews[] = {
    {SchoolLobby, SouthHall, {402432, -12172, 76800, 409600, -6912, 89293}, 0},
    {OtherworldCourtyard, OtherworldNorthHall, {-80691, -10451, -216468, -80438, -5852, -238997}, 0},
    {OtherworldNorthHall, OtherworldCourtyard, {546816, -8003, 772695, 546561, -3404, 795226}, 0},
    {OtherworldLobby, OtherworldNorthHall, {409600, -7987, 561752, 409356, -3388, 584283}, 0},
    {OtherworldNorthHall, OtherworldLobby, {546816, -8003, 789510, 547058, -3404, 766981}, 0},
    {OtherworldSideHall, OtherworldNorthHall, {543744, -8601, 576307, 543976, -2816, 564018}, 0},
    {OtherworldNorthHall, OtherworldSideHall, {564838, -8003, 789510, 565091, -3404, 766981}, 0},
    {OtherworldEastHall, OtherworldSideHall, {441548, -8003, 297991, 441777, -3404, 275462}, 0},
    {OtherworldSideHall, OtherworldEastHall, {560912, -8601, 572802, 571566, -2816, 564423}, 0},
    {BasementStair, FirstFloor, {224047, -10240, -85118, 234373, -10000, -77339}, 0},
    {BoilerRoom, BasementStair, {88832, -6921, -68113, 88695, -2816, -84057}, 0},
    {BasementStair, BoilerRoom, {220964, -7987, -70451, 243480, -3687, -70198}, 0},
    {FirstFloor, BasementStair, {442003, -5049, 182974, 451525, 736, 173841}, 0},
    {OtherworldWestClassroomNorth, OtherworldUpperWestHall, {-575199, -8704, 588235, -564958, -4096, 596170}, 595558},
    {OtherworldWestClassroomNorth, OtherworldUpperWestHall, {-571772, -8704, 561894, -564724, -4096, 549871}, 551321},
    {OtherworldUpperWestHall, OtherworldWestClassroomNorth, {-407372, -8003, 292044, -384850, -3319, 292272}, 292044},
    {OtherworldUpperWestHall, OtherworldWestClassroomNorth, {-407373, -8003, 249036, -384851, -3319, 249264}, 249036},
    {OtherworldWestClassroomSouth, OtherworldWestClassroomNorth, {-573408, -10916, 424463, -580464, -4096, 435163}, 0},
    {OtherworldWestClassroomNorth, OtherworldWestClassroomSouth, {-578307, -8704, 564107, -582614, -4096, 552360}, 0},
    {OtherworldWestClassroomSouth, OtherworldUpperWestHall, {-569161, -10955, 402212, -562234, -4096, 390059}, 391577},
    {OtherworldWestClassroomSouth, OtherworldUpperWestHall, {-572641, -10906, 428399, -562446, -4096, 436470}, 435814},
    {OtherworldUpperWestHall, OtherworldWestClassroomSouth, {-407373, -8003, 196608, -384851, -3319, 196836}, 196608},
    {OtherworldUpperWestHall, OtherworldWestClassroomSouth, {-407372, -8003, 239206, -384850, -3319, 239434}, 239206},
    {OtherworldUpperNorthHall, OtherworldUpperWestHall, {-138265, -8003, 784384, -115743, -3319, 784612}, 0},
    {OtherworldUpperWestHall, OtherworldUpperNorthHall, {-397089, -8003, 289996, -419608, -3319, 289766}, 0},
    {OtherworldUpperSouthHall, OtherworldUpperWestHall, {-119833, -8003, 81920, -97311, -3319, 82148}, 0},
    {OtherworldUpperWestHall, OtherworldUpperSouthHall, {-397089, -8003, 198246, -419608, -3319, 198016}, 0},
    {OtherworldUpperSouthHall, OtherworldLockerRoom, {-63897, -8003, 76774, -64127, -3319, 99296}, 0},
    {OtherworldLibraryReserve, OtherworldUpperNorthHall, {-411904, -10240, 567296, -396508, -2816, 565772}, 0},
    {OtherworldUpperNorthHall, OtherworldLibraryReserve, {-65945, -8003, 789521, -65717, -3305, 767003}, 0},
    {OtherworldLibrary, OtherworldLibraryReserve, {-253952, -7680, 571392, -257008, -2816, 586140}, 0},
    {OtherworldUpperEastHall, OtherworldLibrary, {-205619, -8003, 298001, -205391, -3319, 275482}, 0},
    {OtherworldLibraryReserve, OtherworldLibrary, {-411904, -10240, 579072, -398950, -2816, 580812}, 0},
    {OtherworldLibrary, OtherworldUpperEastHall, {-246431, -7680, 571392, -261354, -2816, 568647}, 0},
    {OtherworldEastClassroomNorth, OtherworldUpperEastHall, {-83623, -10964, 421097, -90632, -2816, 433172}, 431718},
    {OtherworldEastClassroomNorth, OtherworldUpperEastHall, {-79585, -10914, 394022, -90312, -2816, 386997}, 387481},
    {OtherworldUpperEastHall, OtherworldEastClassroomNorth, {-198843, -8003, 294502, -221362, -3319, 294272}, 294502},
    {OtherworldUpperEastHall, OtherworldEastClassroomNorth, {-198843, -8003, 251904, -221362, -3319, 251674}, 251904},
    {OtherworldEastClassroomSouth, OtherworldUpperEastHall, {-79589, -10913, 230182, -90312, -2816, 223157}, 223641},
    {OtherworldEastClassroomSouth, OtherworldUpperEastHall, {-83620, -10965, 257259, -90632, -2816, 269332}, 267878},
    {OtherworldUpperEastHall, OtherworldEastClassroomSouth, {-198843, -8003, 199475, -221362, -3319, 199245}, 199475},
    {OtherworldUpperEastHall, OtherworldEastClassroomSouth, {-198843, -8003, 242073, -221362, -3319, 241843}, 242073},
    {OtherworldEastClassroomSouth, OtherworldEastClassroomNorth, {-77438, -10978, 255164, -72750, -2816, 266770}, 0},
    {OtherworldEastClassroomNorth, OtherworldEastClassroomSouth, {-79569, -10905, 398686, -72384, -2816, 388044}, 0},
    {OtherworldUpperNorthHall, OtherworldUpperEastHall, {-62444, -8003, 784384, -84957, -3282, 784130}, 0},
    {OtherworldUpperSouthHall, OtherworldUpperEastHall, {-44014, -8003, 81920, -66533, -3319, 81690}, 0},
    {OtherworldUpperEastHall, OtherworldUpperNorthHall, {-209126, -8003, 292864, -186604, -3319, 293092}, 0},
    {OtherworldUpperEastHall, OtherworldUpperSouthHall, {-209126, -8003, 201113, -186604, -3319, 201341}, 0},
    {OtherworldUpperEastHall, OtherworldEastLanding, {-204155, -5161, 184255, -195458, 624, 173975}, 0},
    {OtherworldEastLanding, OtherworldUpperEastHall, {441903, -10240, 180089, 451754, -5616, 188747}, 0},
    {OtherworldEastLanding, OtherworldEastHall, {445360, -8617, 179794, 442678, -2832, 191896}, 0},
    {OtherworldEastHall, OtherworldEastLanding, {441856, -8617, 210085, 443442, -2832, 197864}, 0},
    {OtherworldBasementStair, OtherworldEastLanding, {226488, -10240, -78237, 238776, -9120, -77629}, 0},
    {OtherworldEastLanding, OtherworldBasementStair, {442022, -4841, 182931, 451554, 944, 173824}, 0},
    {OtherworldBasementStorage, OtherworldBasementStair, {75785, -6144, -236288, 88075, -2816, -236761}, 0},
    {OtherworldBasementStair, OtherworldBasementStorage, {220953, -7987, -93388, 233625, -3920, -93258}, 0},
    {OtherworldBasementStair, OtherworldBoilerRoom, {220956, -7987, -70451, 233626, -3920, -70321}, 0},
    {NorthClassroom, OtherworldEastHall, {567327, -10982, 420909, 560623, -4096, 433260}, 431718},
    {NorthClassroom, OtherworldEastHall, {572418, -10944, 393185, 561236, -4096, 387192}, 387481},
    {OtherworldEastHall, NorthClassroom, {448313, -8003, 294502, 425784, -3404, 294247}, 294502},
    {OtherworldEastHall, NorthClassroom, {448313, -8003, 251904, 425784, -3404, 251649}, 251904},
    {SouthClassroom, NorthClassroom, {581555, -10993, 255217, 586700, -4096, 266703}, 0},
    {NorthClassroom, SouthClassroom, {570480, -10941, 398047, 578974, -4096, 388095}, 0},
    {OtherworldEastHall, SouthClassroom, {448313, -8003, 199475, 425784, -3404, 199220}, 0},
    {SouthClassroom, OtherworldEastHall, {579417, -10936, 231074, 569176, -4096, 223092}, 0},
    {OtherworldSouthHall, OtherworldEastHall, {611334, -8003, 81920, 588805, -3404, 81676}, 0},
    {OtherworldEastHall, OtherworldSouthHall, {438052, -8003, 201113, 460583, -3404, 201355}, 0},
    {OtherworldReception, OtherworldSouthHall, {245231, -9728, 77312, 232122, -5120, 83159}, 0},
    {OtherworldSouthHall, OtherworldReception, {538257, -8617, 81784, 539127, -2832, 69512}, 0},
    {OtherworldWestHall, OtherworldReception, {254163, -8003, 173670, 231634, -3404, 173415}, 0},
    {OtherworldReception, OtherworldWestHall, {246138, -9728, 77312, 233955, -5120, 79183}, 0},
    {OtherworldUpperWestHall, OtherworldUpperRestroom, {-407361, -8003, 168755, -384830, -3404, 169008}, 0},
    {OtherworldWestHall, OtherworldRestroom, {243902, -8003, 170393, 266433, -3404, 170646}, 0},
    {OtherworldWestHall, OtherworldMensRestroom, {243891, -8003, 183500, 266413, -3319, 183728}, 0},
    {TeachersSouth, OtherworldWestHall, {78870, -8601, 401479, 86656, -2816, 390191}, 391577},
    {TeachersSouth, OtherworldWestHall, {77134, -8601, 427665, 86658, -2816, 436794}, 435814},
    {TeachersNorth, OtherworldWestHall, {83627, -8601, 585217, 90800, -2816, 597155}, 0},
    {OtherworldWestHall, TeachersSouth, {243902, -8003, 196608, 266433, -3404, 196850}, 196608},
    {OtherworldWestHall, TeachersSouth, {243902, -8003, 239206, 266433, -3404, 239448}, 239206},
    {TeachersNorth, TeachersSouth, {72704, -8601, 563336, 72934, -2816, 551019}, 0},
    {TeachersSouth, TeachersNorth, {76797, -8601, 425958, 67874, -2816, 435622}, 0},
    {OtherworldWestHall, TeachersNorth, {243902, -8003, 292044, 266433, -3404, 292297}, 0},
    {OtherworldNorthHall, OtherworldWestHall, {508902, -8003, 784384, 531424, -3319, 784612}, 0},
    {OtherworldWestHall, OtherworldNorthHall, {254174, -8003, 289996, 231639, -3404, 289741}, 0},
    {OtherworldStorage, OtherworldNorthHall, {409088, -11008, 412787, 407044, -4096, 400625}, 0},
    {OtherworldNorthHall, OtherworldStorage, {512409, -8003, 789521, 512603, -3392, 766986}, 0},
    {OtherworldUpperWestHall, OtherworldWestHall, {-399991, -4873, 309222, -410324, 912, 317009}, 0},
    {OtherworldWestHall, OtherworldUpperWestHall, {250053, -10240, 311239, 240399, -5664, 302278}, 0},
    {RoofStairs, OtherworldUpperWestHall, {-235556, -15631, -71168, -247844, -1440, -70346}, 0},
    {SchoolRooftop, RoofStairs, {-110944, -13433, -41519, -122539, 0, -46334}, 0},
    {RoofStairs, SchoolRooftop, {-258816, -1962, -71168, -237567, -6400, -70451}, 0},
    {OtherworldUpperWestHall, RoofStairs, {-399719, -10240, 309529, -410531, -5632, 302676}, 0}
};
static const CameraPose *doorView;
static const CameraPose otherworldArrival = {-72982, -14626, -228551, -77354, -3034, -252059};
static bool northPassageRoad;
enum { PassageRoadSplit = -243712 }; // Q4(-59.5 m), converted to Q12.

static int limitToRoad(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static int limitChaseAxis(int value, int low, int high)
{
    // vcAdjustXzInLimAreaUsingMIN_IN_ROAD_DIST reserves a metre at each
    // side of the authored road. Narrow roads use their centre line.
    const int clearance = 4096;
    if (high-low < 2*clearance) return (low+high)/2;
    return limitToRoad(value, low+clearance, high-clearance);
}

enum { MaxChaseClearance = 4*4096 };

// vcFlipFromCamExclusionArea uses a radius of 1.3 m behind Harry and
// up to 4 m in front. Interpolate against the cosine to stay in Q12.
static bool insideChaseClearance(int dx, int dz, int facingX, int facingZ)
{
    static const int cosine[] = {4096, 3784, 2896, 1567, 0, -1567, -2896, -3784, -4096};
    static const int radius[] = {16384, 16384, 15155, 13107, 11059, 9420, 7782, 6144, 5324};
    if (abs(dx) >= MaxChaseClearance || abs(dz) >= MaxChaseClearance) return false;
    int distance = sqrt32(dx*dx + dz*dz);
    if (!distance) return true;
    int dot = limitToRoad((dx*facingX + dz*facingZ)/distance, -4096, 4096);
    unsigned span = 1;
    while (dot < cosine[span]) span++;
    int clearance = radius[span] + (radius[span-1]-radius[span])*(dot-cosine[span]) /
                    (cosine[span-1]-cosine[span]);
    return distance < clearance;
}

static int chaseAxisOffset(int along, int across, int previous, int facing, int crossFacing)
{
    // Keep the current side of Harry if a straight crossing would pass
    // inside the exclusion radius. Search along the length of the road.
    bool lower = along < 0;
    if (lower != (previous < 0) && insideChaseClearance(0, across, facing, crossFacing)) {
        lower = previous < 0;
        along = 0;
    }
    if (!insideChaseClearance(along, across, facing, crossFacing)) return along;

    int minDistance = abs(along), maxDistance = MaxChaseClearance;
    while (maxDistance-minDistance > 64) {
        int trial = (minDistance+maxDistance)/2;
        if (insideChaseClearance(lower ? -trial : trial, across, facing, crossFacing))
            minDistance = trial;
        else
            maxDistance = trial;
    }
    return lower ? -maxDistance : maxDistance;
}

// MAP1_S00 camera_paths: two fixed positions and a higher priority road by
// the cabinet. Horizontal bounds and camera coordinates use the PS1 Q4 units.
typedef struct {
    int16_t lowX, highX, lowZ, highZ, eyeX, eyeZ, eyeY, watchY;
} InfirmaryRoad;
static const InfirmaryRoad infirmaryRoads[] = {
    {896, 960, 2208, 2304, 984, 2256, -24, -23},
    {960, 1008, 2208, 2304, 955, 2281, -43, -20},
    {976, 1008, 2281, 2304, 968, 2265, -43, -20}
};
static unsigned infirmaryRoad;

static int roadDistance(const InfirmaryRoad *r)
{
    int dx = x - limitToRoad(x, r->lowX*256, r->highX*256);
    int dz = z - limitToRoad(z, r->lowZ*256, r->highZ*256);
    return abs(dx) + abs(dz);
}

static void updateInfirmaryCamera(void)
{
    // vcSetCurNearRoadInVC_WORK gives the current road a 0.35-metre
    // advantage and holds an effect road until twice that distance outside.
    int distances[3];
    for (unsigned i = 0; i < 3; i++) distances[i] = roadDistance(&infirmaryRoads[i]);
    unsigned next = distances[0] < distances[1] ? 0 : 1;
    if (!distances[2]) infirmaryRoad = 2;
    else if (infirmaryRoad == 2 && distances[2] < 2*1433) return;
    else if (distances[next] < distances[infirmaryRoad]-1433) infirmaryRoad = next;
}

enum { ChaseArea, ChaseAlongX, ChaseAlongZ };

typedef struct {
    int16_t minX, maxX, minZ, maxZ;
    uint8_t axis;
} ChaseRoad;

// Horizontal bounds in the original camera roads' Q4 units.
static const ChaseRoad chaseRoads[] = {
    [FirstFloor]    = {1710, 1756,   680, 1169, ChaseAlongZ},
    [SouthHall]     = {2086, 2393,   294,  337, ChaseAlongX},
    [OtherworldSouthHall] = {2086, 2393, 294, 337, ChaseAlongX},
    [OtherworldReception] = {900, 992, 302, 302, ChaseAlongX},
    [OtherworldWestHall] = {947, 993, 646, 952, ChaseAlongZ},
    [OtherworldUpperWestHall] = {-1596, -1545, 646, 748, ChaseAlongZ},
    [NorthHall]     = {1982, 2289,  3043, 3089, ChaseAlongX},
    [Courtyard]     = {-436, -196, -1096, -848, ChaseArea},
    [OtherworldCourtyard] = {-436, -196, -1096, -848, ChaseArea},
    [OtherworldLobby] = {1572, 1572, 2188, 2272, ChaseAlongZ},
    [SchoolLobby] = {1632, 1632, 292, 292, ChaseArea},
    [OtherworldStorage] = {1598, 1598, 1560, 1672, ChaseAlongZ},
    [RoofStairs] = {-1011, -921, -278, -278, ChaseAlongX},
    [SchoolRooftop] = {-491, -200, -292, -144, ChaseArea},
    [OtherworldSideHall] = {2108, 2364, 2187, 2291, ChaseAlongX},
    [OtherworldEastHall] = {1710, 1756, 964, 1169, ChaseAlongZ},
    [OtherworldUpperEastHall] = {-814, -771, 684, 964, ChaseAlongZ},
    [OtherworldUpperNorthHall] = {-545, -238, 3038, 3081, ChaseAlongX},
    [OtherworldUpperSouthHall] = {-473, -166, 294, 345, ChaseAlongX},
    [OtherworldLibraryReserve] = {-1609, -1609, 2200, 2278, ChaseAlongZ},
    [OtherworldLibrary] = {-1008, -921, 2232, 2232, ChaseAlongX},
    [TeachersSouth] = {252, 355, 1523, 1718, ChaseArea},
    [TeachersNorth] = {268, 371, 2137, 2332, ChaseArea},
    [NorthClassroom] = {2182, 2265, 1505, 1681, ChaseArea},
    [SouthClassroom] = {2212, 2297, 867, 1041, ChaseArea},
    [OtherworldWestClassroomSouth] = {-2272, -2188, 1534, 1708, ChaseArea},
    [OtherworldWestClassroomNorth] = {-2283, -2198, 2158, 2332, ChaseArea},
    [OtherworldEastClassroomSouth] = {-361, -278, 867, 1041, ChaseArea},
    [OtherworldEastClassroomNorth] = {-361, -278, 1507, 1681, ChaseArea},
    [EastCorridor]  = {-814, -771,   684, 1168, ChaseAlongZ},
    [SchoolCorridor] = {-473, -166,   294,  345, ChaseAlongX},
    [UpperNorthHall] = {-545, -238,  3038, 3081, ChaseAlongX},
    [BasementStair]  = {859, 907, -380, -256, ChaseArea},
    [OtherworldBasementStair] = {859, 907, -380, -256, ChaseArea},
    [OtherworldBasementStorage] = {112, 528, -512, -96, ChaseArea},
    [BoilerRoom]     = {347, 347, -328, -224, ChaseAlongZ}
};

static bool nearSchoolDoors(void)
{
    return x < -262*4096 && z >= -190*4096 && z < -170*4096;
}

enum { DoorwayDistance = 9421 }; // 2.3 metres, Q12.

static bool advanceDoorRail(void)
{
    // vcRetThroughDoorCamEndF. A turn can end the rail after Harry has
    // moved half a metre, and walking clear always ends it at 2.3 metres.
    int dx = x-entryX, dz = z-entryZ;
    int distance = sqrt32(dx*dx + dz*dz);
    int headingX = sinLerp(yaw*8), headingZ = cosLerp(yaw*8);
    if (distance > DoorwayDistance || (distance > 2048 && dx*headingX + dz*headingZ < distance*1401)) {
        throughDoor = false;
        followingRoad = true;
        return false;
    }

    // vcMakeIdealCamPosUseTHROUGH_DOOR_CAM_PARAM, using the school rail.
    int turn = ((yaw-entryYaw+2048)&4095)-2048;
    int sweep = abs(turn) > 512 ? (abs(turn)-512)*4/3 : 0;
    int forward = 3072-(2867*cosLerp(sweep*8) >> 12);
    int lateral = -(2458*sinLerp(turn*8) >> 12);
    int railX = sinLerp(entryYaw*8), railZ = cosLerp(entryYaw*8);
    int along = (dx*railX + dz*railZ) >> 12;
    // Keep the near plane behind Harry's head during the close entry shot.
    if (abs(turn) <= 796 && forward > along-1433) forward = along-1433;
    int targetX = entryX + ((forward*railX + lateral*railZ) >> 12);
    int targetZ = entryZ + ((forward*railZ - lateral*railX) >> 12);
    roadEyeX += (targetX-roadEyeX)/10;
    roadEyeZ += (targetZ-roadEyeZ)/10;
    return true;
}

static CameraPose arenaView(void)
{
    if (arenaIntroActive())
        return (CameraPose){80773, -21299, -113049, 80773, -13516, -98304};
    int blend = arenaCameraBlend();
    int eyeZ = limitToRoad(z-7936-(9322*blend >> 12), -114688, -71270);
    return (CameraPose){x-1465+(1436*blend >> 12), -9630-(10938*blend >> 12), eyeZ,
                        x+1511-(1511*blend >> 12), -6400-(1549*blend >> 12),
                        z+12279-(8183*blend >> 12)};
}

static void trackArenaAim(const CameraRoad *road, const CameraFocus *focus, int dt)
{
    if (arenaIntroActive() || (!arenaAim.active && !cameraSearch)) return;
    CameraPose wanted = arenaView();
    const CameraSubject subject = {{x, 0, z}, -6963, yaw, speed, 0, focus != NULL};
    CameraVector search;
    bool lookingAhead = cameraSearch && road && arenaSearchAvailable() &&
        cameraFarWatch(road, subject.position, focus, sinLerp(yaw*8), cosLerp(yaw*8), &search);
    if (!arenaAim.active && !lookingAhead) return;
    if (!arenaAim.active) cameraTrackAim(&arenaAim, wanted, &subject, false, 0);
    if (lookingAhead) {
        wanted.watchX = search.x;
        wanted.watchY = search.y;
        wanted.watchZ = search.z;
    }
    if (cameraTrackAim(&arenaAim, wanted, &subject, false, dt) && !lookingAhead)
        arenaAim.active = false;
}

static void trackRoadAim(const CameraSubject *subject, int dt)
{
    if (!roadCamera.active || cameraRoadMode(roadCamera.road) == CameraSettle) return;
    CameraVector actor = subject->position;
    int sine = sinLerp(subject->heading*8), cosine = cosLerp(subject->heading*8);
    CameraPose wanted = cameraRoadWatch(roadCamera.road, roadCamera.eye, actor.x, actor.z, actor.y, sine, cosine);
    CameraVector search;
    CameraFocus focus;
    bool nearEnemy = cameraSearch && enemyCameraFocus(x, z, &focus);
    bool lookingAhead = cameraSearch &&
                        cameraFarWatch(roadCamera.road, actor, nearEnemy ? &focus : NULL, sine, cosine, &search);
    if (lookingAhead) {
        wanted.watchX = search.x;
        wanted.watchY = search.y;
        wanted.watchZ = search.z;
    }
    bool frameActor = !lookingAhead && cameraRoadMode(roadCamera.road) == CameraChase;
    cameraTrackAim(&roadCamera.aim, wanted, subject, frameActor, dt);
}

static CameraSubject roadSubject(int dt, int yawDelta)
{
    int ground = collisionFloor(x, z).height;
    return (CameraSubject){{x, ground, z}, ground-6963, yaw, speed, dt ? yawDelta*4096/dt : 0, false};
}

static bool usesSharedChase(SchoolRoom room)
{
    return room == Courtyard || room == SouthHall || room == NorthHall || room == UpperNorthHall;
}

static void buildPlayerPose(ActorMatrix *pose, unsigned count, const ActorMatrix *root);

static CameraHead playerCameraHead(const CameraSubject *subject)
{
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    CameraVector p = subject->position;
    ActorMatrix root = {.r = {{cosine,0,sine},{0,4096,0},{-sine,0,cosine}},
                        .t = {p.x>>4,p.y>>4,p.z>>4}};
    ActorMatrix pose[3];
    buildPlayerPose(pose, 3, &root);
    const ActorMatrix *head = &pose[2];
    // vcMakeHeroHeadPos samples 0.1 m above the head bone and raises that point another 0.3 m.
    static const int16_t offset[3] = {0,-25,0};
    static const CameraHeadMotion animations[RunForward+1] = {
        [Idle] = CameraHeadIdle, [WalkForward] = CameraHeadWalk, [RunForward] = CameraHeadRun,
        [TurnLeft] = CameraHeadTurn, [TurnRight] = CameraHeadTurn, [LookAround] = CameraHeadLook
    };
    CameraHead result = {
        .position = {16*(head->t[0]+actorDot(head->r[0],offset)),
                     16*(head->t[1]+actorDot(head->r[1],offset))-1228,
                     16*(head->t[2]+actorDot(head->r[2],offset))},
        .heading = yaw,
        .motion = clip <= RunForward ? animations[clip] : CameraHeadOther
    };
    memcpy(result.rotation, head->r, sizeof result.rotation);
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
    CameraHeadWatch headWatch = weight ? cameraBlendDoorHead(&watch, &head, weight, focus != NULL)
                                     : (CameraHeadWatch){0};
    cameraTrackDoorAim(&roadCamera.aim, watch, subject, headWatch, dt);
    return true;
}

static bool tickRoad(const CameraRoads *roads, const CameraSubject *subject, int dt)
{
    if (!cameraTickRoad(&roadCamera, roads, roadIndex, subject, dt, cameraSearch)) return false;
    trackRoadAim(subject, dt);
    return true;
}

static void advanceRoadCamera(int dt, int yawDelta)
{
    SchoolRoom room = roomCurrent();
    if (roomEntry && (abs(x-entryX) > DoorwayDistance || abs(z-entryZ) > DoorwayDistance))
        roomEntry = false;
    MapOverlay overlay = roomOverlay(room);
    if (overlay != cameraOverlay) {
        roadIndex = CameraNoRoad;
        cameraOverlay = overlay;
    }
    const CameraRoads *roads = &cameraRoads[overlay];
    int heading = speed ? moveHeading : yaw;
    CameraFocus focus;
    bool nearEnemy = enemyCameraFocus(x, z, &focus) ||
                     (room == SplitHeadArena && !arenaIntroActive() && splitHeadCameraFocus(x, z, &focus));
    if (roads->count && (roadIndex == CameraNoRoad || x != sampledRoadX || z != sampledRoadZ ||
                         heading != sampledRoadHeading || nearEnemy != sampledNearEnemy)) {
        roadIndex = cameraSelectRoad(roads, roadIndex, x, z, heading, nearEnemy);
        sampledRoadX = x;
        sampledRoadZ = z;
        sampledRoadHeading = heading;
        sampledNearEnemy = nearEnemy;
    }
    if (room == SplitHeadArena) {
        trackArenaAim(roadIndex == CameraNoRoad ? NULL : &roads->roads[roadIndex],
                      nearEnemy ? &focus : NULL, dt);
        return;
    }
    if (arrivalRail.active) {
        CameraSubject subject = roadSubject(dt, yawDelta);
        subject.nearEnemy = nearEnemy;
        if (roadIndex != CameraNoRoad && tickArrivalRail(roads, &subject, nearEnemy ? &focus : NULL, dt)) return;
        arrivalRail.active = false;
        followingRoad = true;
    }
    bool fixed = roadIndex != CameraNoRoad && cameraRoadMode(&roads->roads[roadIndex]) == CameraFixedAngle;
    if (room == MusicRoom || room == EquipmentRoom) {
        bool musicChase = roadIndex == MusicRoomChaseRoad || roadIndex == MusicRoomEffectRoad;
        if (roadIndex != CameraNoRoad &&
            (room == EquipmentRoom || fixed || (musicChase && (!roomEntry || roadCamera.active)))) {
            const CameraSubject subject = roadSubject(dt, yawDelta);
            tickRoad(roads, &subject, dt);
        } else roadCamera.active = false;
        return;
    }
    if (room == ChemistryLab) {
        if (roadIndex != CameraNoRoad) {
            const CameraSubject subject = roadSubject(dt, yawDelta);
            if (cameraTickPointChase(&roadCamera, &roads->roads[roadIndex], x, z, subject.topY,
                                     speed, subject.angularSpeed, dt, cameraSearch))
                trackRoadAim(&subject, dt);
        } else roadCamera.active = false;
        return;
    }
    bool followSharedRoad = usesSharedChase(room) || (room == EastCorridor && roadCamera.active);
    if (!followSharedRoad) {
        roadCamera.active = false;
    }
    if (room == SchoolStreet) {
        if (nearSchoolDoors()) {
            roadEyeX = x-11766;
            roadEyeZ = z+2972;
            return;
        }
        // Midwich and Bradbury's wide roads feed into the narrow
        // north-south alley. These bounds are from MAP2_S00's camera roads.
        int angle = (yaw+2048-136)*8;
        int eyeX = x+4*sinLerp(angle), eyeZ = z+4*cosLerp(angle);
        if (x > -186*4096 && x < -170*4096 && z >= -212*4096 && z < -148*4096)
            eyeX = limitToRoad(eyeX, -754432, -736544);
        else if (x >= -142*4096 && x < -126*4096 && z > -200*4096 && z < -150*4096)
            eyeX = limitToRoad(eyeX, -563200, -546816);
        else if (x >= -70*4096 && x < -56*4096 && z > -204*4096 && z < -93*4096)
            eyeX = limitToRoad(eyeX, -66*4096, -60*4096);
        else if (x >= -75*4096 && z >= -92*4096 && z < -80*4096)
            eyeZ = limitToRoad(eyeZ, -88*4096, -80*4096);
        else if (x < -249*4096 && z > -208*4096)
            eyeX = limitToRoad(eyeX, -1050624, -1036288);
        else if (z < -204*4096)
            eyeZ = limitToRoad(eyeZ, -208*4096, -192*4096);
        roadEyeX += (eyeX-roadEyeX)/6;
        roadEyeZ += (eyeZ-roadEyeZ)/6;
        return;
    }
    if (room == GordonYard || room == GordonHouse || room == BalkanChurch || room == BridgeControl) return;
    if (room == Infirmary) {
        updateInfirmaryCamera();
        return;
    }
    if (room == TowerPassage) {
        northPassageRoad = z > PassageRoadSplit + (northPassageRoad ? -1433 : 1433);
        // MAP1_S00 uses a west-side rail and a stationary road at the
        // ramp. Keep the moving eye on its side of the actor clearance.
        const int minZ = -258048, maxZ = -237984, railX = -248832;
        int along = 2*cosLerp((yaw+2048-136)*8);
        int ideal = limitToRoad(z+along, minZ, maxZ) - z;
        int offset = chaseAxisOffset(ideal, railX-x, roadEyeZ-z, cosLerp(yaw*8), sinLerp(yaw*8));
        int target = limitToRoad(z+offset, minZ, maxZ);
        roadEyeZ += limitToRoad((target-roadEyeZ)/7, -288, 288);
        return;
    }
    if (room == ClockTower || room == FarClockTower ||
        room == OtherworldLockerRoom || room == OtherworldBoilerRoom || room == OtherworldMensRestroom ||
        roomIsRestroom(room) || otherworldIntroActive() || boilerReturnActive() || churchBellActive()) return;
    if (throughDoor && advanceDoorRail()) return;
    // Leave the entry view as Harry walks out along the road. The small
    // chase road places the ideal eye two metres away, twelve degrees to
    // one side of the heading opposite Harry (vcMakeIdealCamPosUseVC_ROAD_DATA).
    bool basement = room == BasementStair || room == OtherworldBasementStair;
    int entryHold = basement || room == BoilerRoom ? 3072 : 8192;
    if (abs(x-entryX) > entryHold || abs(z-entryZ) > entryHold)
        followingRoad = true;
    if (!followingRoad) {
        // From the music room, the settle road slides into place while
        // the normal watch target already responds to Harry's heading.
        if (room == SchoolCorridor && !doorRail) roadEyeZ += (83807-roadEyeZ)/10;
        return;
    }
    if (followSharedRoad && roadIndex != CameraNoRoad) {
        CameraSubject subject = roadSubject(dt, yawDelta);
        subject.nearEnemy = nearEnemy;
        // Carry the arrival eye into the evaluator when the doorway releases control.
        if (!roadCamera.active && !fixed && (doorRail || doorView)) {
            CameraVector arrival = {roadEyeX, doorView ? doorView->y : subject.position.y-7987, roadEyeZ};
            roadCamera = (CameraMotion){.target = arrival, .eye = arrival, .road = &roads->roads[roadIndex],
                                        .active = true, .idealHeading = yaw+2048, .exclusionRadius = -1};
        }
        if (tickRoad(roads, &subject, dt)) return;
    }
    int angle = (yaw + 2048 - 136)*8;
    int sx = x + 2*sinLerp(angle), sz = z + 2*cosLerp(angle);
    static const ChaseRoad basementRamp = {913, 913, -331, -284, ChaseAlongZ};
    static const ChaseRoad eastLowerHall = {1710, 1756, 762, 964, ChaseAlongZ};
    const ChaseRoad *road = &chaseRoads[room == OtherworldNorthHall ? NorthHall : room];
    static const ChaseRoad reserveWest = {-1580, -1580, 2200, 2278, ChaseAlongZ};
    if (room == OtherworldLibraryReserve && x < -99*4096 && z >= 572416 && z < 575744)
        road = &reserveWest;
    // SC01FF's alcove is beside the ramp. Enter the ramp road only
    // between its two side walls.
    if (room == BasementStair && x >= 57*4096 && z >= -84784 && z <= -71264)
        road = &basementRamp;
    if (room == OtherworldEastLanding) road = &eastLowerHall;
    if (room == OtherworldEastHall && z < eastLowerHall.maxZ*256) road = &eastLowerHall;
    static const ChaseRoad upperEastNorth = {-814, -771, 966, 1168, ChaseAlongZ};
    if (room == OtherworldUpperEastHall && z >= upperEastNorth.minZ*256) road = &upperEastNorth;
    static const ChaseRoad westUpperHall = {947, 993, 952, 1236, ChaseAlongZ};
    if (room == OtherworldWestHall && z >= westUpperHall.minZ*256) road = &westUpperHall;
    static const ChaseRoad upperWestMiddle = {-1596, -1545, 750, 952, ChaseAlongZ};
    static const ChaseRoad upperWestNorth = {-1596, -1545, 953, 1235, ChaseAlongZ};
    if (room == OtherworldUpperWestHall && z >= upperWestMiddle.minZ*256)
        road = z >= upperWestNorth.minZ*256 ? &upperWestNorth : &upperWestMiddle;
    int minX = road->minX*256, maxX = road->maxX*256;
    int minZ = road->minZ*256, maxZ = road->maxZ*256;
    sx = limitChaseAxis(sx, minX, maxX);
    sz = limitChaseAxis(sz, minZ, maxZ);
    if (road->axis != ChaseArea) {
        int facingX = sinLerp(yaw*8), facingZ = cosLerp(yaw*8);
        if (road->axis == ChaseAlongX) {
            int offset = chaseAxisOffset(sx-x, sz-z, roadEyeX-x, facingX, facingZ);
            sx = limitChaseAxis(x+offset, minX, maxX);
        } else {
            int offset = chaseAxisOffset(sz-z, sx-x, roadEyeZ-z, facingZ, facingX);
            sz = limitChaseAxis(z+offset, minZ, maxZ);
        }
    }
    roadEyeX += (sx-roadEyeX)/10;
    roadEyeZ += (sz-roadEyeZ)/10;
}

bool playerReady(void)
{
    return ready;
}

bool playerLoad(FILE *file, unsigned version)
{
    roomVersion = version;
    if (fread(&vertexCount, 2, 1, file) != 1 || vertexCount > 384 || !vertexCount ||
        fread(&batchCount, 2, 1, file) != 1 || batchCount > 30 || !batchCount ||
        fread(bones, sizeof bones, 1, file) != 1)
        return false;
    uint16_t clips = 1;
    if (version >= 3 && (fread(&clips, 2, 1, file) != 1 || clips != (version == 5 ? 7 : version == 4 ? 5 : 3)))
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
    if (fread(magic, 4, 1, file) != 1 || memcmp(magic, "SHM", 3) ||
        (magic[3] != '1' && magic[3] != '2')) return false;
    extraMoves = magic[3] == '2';
    unsigned end = extraMoves ? QuickTurn : RunForward;
    unsigned count = firstFrame[end]+frameCount[end]-firstFrame[RunForward];
    runReady = fread(frames+firstFrame[RunForward], sizeof frames[0], count, file) == count &&
               fgetc(file) == EOF && !ferror(file);
    return runReady;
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

// Digital Player_LowerBodyUpdate with the native collision query.
static unsigned locomotion(PlayerMoveInput input, int dt)
{
    int turn = input.turn, walk = input.walk;
    unsigned frame = frameQ12 >> 12;
    int acceleration = dt * 1638 / 136;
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
    } else if (quickTurnRequested && extraMoves) {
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
    if (extraMoves && input.sidestep)
        return input.sidestep < 0 ? StepLeft : StepRight;
    int direction = clip == WalkForward || clip == RunForward ? 1 : clip == WalkBackward ? -1 : 0;
    bool run = runReady && input.run && walk > 0;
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
    yaw = (yaw + ((turn * turnRate * dt) >> 4)) & 4095;
    if (speed) stepPlayer(yaw+(walk < 0 ? 2048 : 0), dt);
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

bool playerLoadCourtyardLook(FILE *file)
{
    return fread(frames+firstFrame[LookAround], sizeof frames[0],
                 frameCount[LookAround], file) == frameCount[LookAround];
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

static bool onLadder(void)
{
    return ladderAge >= (ladderAscending ? LadderAscentMotion : 0);
}

bool playerActionDone(PlayerAction action)
{
    return clip == scripted[action] &&
           frameQ12 == (frameCount[clip]-1)*4096;
}

void playerFireWeapon(const CombatFirearm *firearm)
{
    if (roomCurrent() == SplitHeadArena) splitHeadShot(firearm, x, z, yaw);
    else enemyShot(firearm, x, z, yaw);
}

void playerStopMovement(void) { speed = hurtVelocity = 0; }

bool playerLoadArenaDamage(FILE *file)
{
    unsigned count = firstFrame[ChurchCall]-firstFrame[ArenaDeath];
    return fread(frames+firstFrame[ArenaDeath], sizeof frames[0], count, file) == count;
}

bool playerLoadEnemyDamage(FILE *file)
{
    unsigned count = firstFrame[GrabReleaseBack]+frameCount[GrabReleaseBack]-firstFrame[GrabFront];
    return playerLoadArenaDamage(file) &&
           fread(frames+firstFrame[GrabFront], sizeof frames[0], count, file) == count;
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
    return (clip >= ArenaDeath && clip <= HurtLeft) || clip >= GrabFront;
}

bool playerGameOverReady(void)
{
    return (clip == ArenaDeath || clip == ArenaBiteDeath) && harryHealth <= 0 &&
           frameQ12 == (frameCount[clip]-1)*4096;
}

static bool tickPlayer(PlayerMoveInput input, PlayerAction action)
{
    if (!ready) return false;
    cameraSearch = input.search;
    if (input.quickTurn && extraMoves && clip != QuickTurn) quickTurnRequested = true;
    halfFrame = !halfFrame;
    if (halfFrame) return false;
    tickFraction += 33366 * 4096;
    int dt = tickFraction / 1000000;
    tickFraction %= 1000000;
    // The original controller regenerates one HP per second while saturated.
    if (harryHealth > 0 && healthSaturation > 0) {
        healthSaturation = healthSaturation > dt ? healthSaturation-dt : 0;
        if (healthSaturation) {
            harryHealth += dt;
            if (harryHealth > MaxPlayerHealth) harryHealth = MaxPlayerHealth;
        }
    }
    unsigned next = clip;
    int previousYaw = yaw;
    bool wasGrabbed = enemyGrabbed();
    bool hurt = playerCombatLocked() && frameQ12 < (frameCount[clip]-1)*4096;
    if (hurt && hurtVelocity) {
        int step = (hurtVelocity*dt) >> 12;
        int direction = hurtDirection*8;
        collisionMove(&x,&z,(sinLerp(direction)*step)>>12,(cosLerp(direction)*step)>>12,0);
        hurtVelocity = hurtVelocity*3/4;
    } else if (!hurt && !wasGrabbed && harryHealth > 0) {
        if (roomVersion < 3) input.turn = 0;
        if (roomVersion < 4) input.walk = input.sidestep = 0;
        next = action == PlayerMove ? locomotion(input, dt) : scripted[action];
    }
    CombatContact contact = {0};
    if (roomCurrent() == SplitHeadArena && !arenaIntroActive()) {
        splitHeadTick(x, z, dt);
        if (harryHealth > 0) contact = splitHeadContact(&x,&z);
    } else if (roomCurrent() != SplitHeadArena) {
        contact = enemyTick(&x,&z,yaw,harryHealth,dt,input.struggle);
        if (harryHealth > 0 && enemyGrabbed()) {
            next = enemyGrabFromBehind() ? GrabBack : GrabFront;
            yaw = enemyGrabFacing(yaw);
            hurtVelocity = speed = 0;
            if (!wasGrabbed) firearmInterrupt();
        } else if (harryHealth > 0 && wasGrabbed) {
            next = clip == GrabBack ? GrabReleaseBack : GrabReleaseFront;
        }
    }
    if (harryHealth > 0) {
        harryHealth = combatRemainingHealth(harryHealth, contact.damage);
        if (contact.fatal || harryHealth <= 0) {
            harryHealth = 0;
            next = contact.fatal ? ArenaBiteDeath : ArenaDeath;
            hurtVelocity = speed = 0;
            firearmInterrupt();
            if (contact.fatal) arenaPlayDeath();
        } else if (contact.stagger && !hurt && !enemyGrabbed() && !wasGrabbed) {
            static const unsigned clips[] = {HurtBack,HurtLeft,HurtFront,HurtRight};
            next = clips[((contact.pushYaw-yaw+512)&4095) >> 10];
            hurtDirection = contact.pushYaw;
            hurtVelocity = 4096;
            speed = 0;
            firearmInterrupt();
        }
    }
    int yawDelta = ((yaw-previousYaw+2048)&4095)-2048;
    advanceRoadCamera(dt, yawDelta);
    enemySoundTick(x, z, &renderedView, dt);
    if (next != clip) {
        blendFrom = firstFrame[clip] + (frameQ12 >> 12);
        clip = next;
        frameQ12 = 0;
        blendQ12 = 4096;
    }
    if (blendQ12) {
        unsigned advance = dt * blendRate[clip];
        blendQ12 = advance < blendQ12 ? blendQ12-advance : 0;
    } else {
        frameQ12 += dt * frameRate[clip] - (clip == LookAround ? dt/10 : 0);
        if (clip < Kneel || (clip >= RunForward && clip <= StepRight) || clip == GrabFront || clip == GrabBack)
            frameQ12 %= frameCount[clip]*4096;
        else if (frameQ12 >= (frameCount[clip]-1)*4096)
            frameQ12 = (frameCount[clip]-1)*4096;
    }
    return true;
}

bool playerTick(int turn, int walk, PlayerAction action)
{
    quickTurnRequested = false;
    return tickPlayer((PlayerMoveInput){.turn = turn, .walk = walk}, action);
}

bool playerFreeMove(PlayerMoveInput input)
{
    return tickPlayer(input, PlayerMove);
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
    roadIndex = CameraNoRoad;
    roadCamera.active = false;
    arrivalRail.active = false;
    arenaAim.active = false;
    cameraSearch = false;
    quickTurnRequested = false;
    speed = 0;
    chancelView = false;
    throughDoor = roomEntry = false;
    entryYaw = heading;
    clip = Idle;
    frameQ12 = blendQ12 = 0;
}

void playerChurchFinish(void)
{
    warp(82576, 82064, 3320);
}

void playerEnterChurchBell(void)
{
    static const CameraPose entrance = {445356, -8617, 183370, 451208, -3928, 163733};
    warp(447283, 176947, 1864);
    entryX = x;
    entryZ = z;
    followingRoad = doorRail = false;
    doorView = &entrance;
    roadEyeX = entrance.x;
    roadEyeZ = entrance.z;
}

void playerBeginLocker(void)
{
    warp(-243138, 75243, 1024);
}

void playerBeginLockerFall(void)
{
    int heading = (int)(atan2f(-251494-x, 85196-z)*651.89865f) & 4095;
    warp(x, z, heading);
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
    doorRail = followingRoad = false;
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
    warp(x, z, yaw);
}

void playerFinishPhone(bool skipped)
{
    static const CameraPose views[] = {
        {88944, -8601, 589088, 68813, -2816, 585695},
        {88798, -8601, 586579, 68667, -2816, 589973}
    };
    warp(skipped ? 83148 : 83294, skipped ? 587776 : 587893, 3072);
    doorView = &views[skipped];
    entryX = x;
    entryZ = z;
    roadEyeX = doorView->x;
    roadEyeZ = doorView->z;
    followingRoad = doorRail = false;
}

void playerFinishOtherworld(bool skipped)
{
    warp(skipped ? -74465 : -74458, skipped ? -254935 : -254955, 3584);
    doorView = &otherworldArrival;
    entryX = x;
    entryZ = z;
    roadEyeX = doorView->x;
    roadEyeZ = doorView->z;
    followingRoad = false;
    doorRail = true;
}

static void warpToLadder(void)
{
    // Both MAP1_S00 callbacks show the same shaft at point 23.
    warp(-230768, -225689, 0);
    clip = ladderAscending ? AscendLadder : DescendLadder;
    ladderHeight = ladderAscending ? -9322 : -9420;
}

bool playerLadderTick(bool skip, SchoolRoom *arrival)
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
            northPassageRoad = ladderTower == FarClockTower;
            roadEyeZ = northPassageRoad ? -252672 : -259584;
            warp(-245760, northPassageRoad ? -230604 : -260915, northPassageRoad ? 2048 : 0);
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
    SchoolRoom from, to;
    int triggerX, triggerZ, halfWidth, halfDepth;
    int arrivalX, arrivalZ, arrivalYaw;
    int eyeX, eyeZ;
};

// TouchAabb stair exits use their destination map point as the arrival
// pose. MAP1_S00 points 80 and 86 connect the basement flight.
static const StairExit stairExits[] = {
    {EastCorridor, FirstFloor, -184320, 174899, 6144, 6144, 454656, 188006, 3072, 441876, 179657},
    {FirstFloor, EastCorridor, 462848, 188006, 6144, 6144, -192512, 174899, 3072, -204178, 184306},
    {FirstFloor, BasementStair, 462848, 174489, 6144, 6144, 237568, -77824, 3072, 224047, -85118},
    {BasementStair, FirstFloor, 245760, -77824, 6144, 6144, 454656, 174489, 3072, 442003, 182974},
    // MAP1_S02 point 93 ascends to MAP1_S03. Point 70 descends.
    {OtherworldEastLanding, OtherworldUpperEastHall, 462848, 188006, 6144, 6144, -192512, 174899, 3072, -204155, 184255},
    {OtherworldUpperEastHall, OtherworldEastLanding, -184320, 174899, 6144, 6144, 454656, 188006, 3072, 441903, 180089},
    // MAP1_S02 points 94 and 100 connect the two lower flights.
    {OtherworldEastLanding, OtherworldBasementStair, 462848, 174489, 6144, 6144, 237568, -77824, 3072, 226488, -78237},
    {OtherworldBasementStair, OtherworldEastLanding, 245760, -77824, 6144, 6144, 454656, 174489, 3072, 442022, 182931},
    // MAP1_S02 point 95 ascends to MAP1_S03. Point 71 returns below it.
    {OtherworldWestHall, OtherworldUpperWestHall, 229376, 303104, 6144, 6144, -413696, 316620, 1024, -399991, 309222},
    {OtherworldUpperWestHall, OtherworldWestHall, -421888, 316620, 6144, 6144, 237568, 303104, 1024, 250053, 311239},
    // MAP1_S03 points 72 and 7 connect the second floor to the roof flight.
    {OtherworldUpperWestHall, RoofStairs, -421888, 303104, 6144, 6144, -249856, -70451, 1024, -235556, -71168},
    {RoofStairs, OtherworldUpperWestHall, -258048, -70451, 6144, 6144, -413696, 303104, 1024, -399719, 309529}
};

void playerEnterRoom(SchoolRoom from, RoomExit exit)
{
    doorView = NULL;
    SchoolRoom to = roomCurrent();
    if (from == SplitHeadArena && to == BoilerRoom) {
        static const CameraPose wake = {90561, -21187, -83756, 87859, -4864, -66600};
        warp(87859, -62504, 2048);
        entryX = x;
        entryZ = z;
        followingRoad = doorRail = false;
        doorView = &wake;
        roadEyeX = wake.x;
        roadEyeZ = wake.z;
        return;
    }
    if (to == SplitHeadArena) {
        // MAP1_S02 overlay exit, MAP1_S05 arrival point 18.
        warp(80773, -94617, 0);
        hurtVelocity = 0;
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
    for (unsigned j = 0; j < sizeof doorViews/sizeof doorViews[0]; j++) {
        const DoorView *view = &doorViews[j];
        if (view->room == to && view->from == from &&
            (!view->doorZ || (d && d->z == view->doorZ))) {
            doorView = &view->camera;
            break;
        }
    }
    const StairExit *stairs = exit.stairs;
    if (stairs) {
        warp(stairs->arrivalX, stairs->arrivalZ, stairs->arrivalYaw);
        entryX = x;
        entryZ = z;
        roomEntry = true;
        followingRoad = doorRail = false;
        roadEyeX = stairs->eyeX;
        roadEyeZ = stairs->eyeZ;
        return;
    }
    if (!d) return;
    int heading = d->nx ? (d->nx > 0 ? 1024 : 3072) : (d->nz > 0 ? 0 : 2048);
    int spawnZ = from == SchoolStreet && to == SchoolLobby ? 68403 : d->z + 1638*d->nz;
    warp(d->x + 1638*d->nx, spawnZ, heading);
    entryX = x;
    entryZ = z;
    roomEntry = true;
    followingRoad = doorRail = false;
    bool useArrivalRail = usesSharedChase(to) || (to == EastCorridor && from == UpperNorthHall);
    if (useArrivalRail && roomArrivalUsesRail(from, d)) {
        cameraOverlay = roomOverlay(to);
        const CameraRoads *roads = &cameraRoads[cameraOverlay];
        roadIndex = cameraSelectRoad(roads, CameraNoRoad, x, z, yaw, false);
        if (roadIndex != CameraNoRoad) {
            const CameraSubject subject = roadSubject(0, 0);
            cameraStartDoorRail(&arrivalRail, subject.position, yaw);
            tickArrivalRail(roads, &subject, NULL, 0);
            return;
        }
    }
    if (roomIsOldTown(to)) {
        roadEyeX = x-3*sinLerp(heading*8);
        roadEyeZ = z-3*cosLerp(heading*8);
        return;
    }
    if (doorView) {
        roadEyeX = doorView->x;
        roadEyeZ = doorView->z;
        doorRail = true;
    } else if (from == EastCorridor || to == EastCorridor) {
        // Camera entry anchors for MAP_POINTS 51 and 36.
        roadEyeX = to == EastCorridor ? -209108 : -41644;
        roadEyeZ = z;
        doorRail = true;
    } else if (to == SchoolCorridor) {
        roadEyeX = -116992;
        roadEyeZ = 79507;
    } else if (to == SchoolLobby) {
        roadEyeX = chaseRoads[to].minX*256;
        roadEyeZ = chaseRoads[to].minZ*256;
    } else if (to == Infirmary) {
        infirmaryRoad = 0;
        updateInfirmaryCamera();
        roadEyeX = infirmaryRoads[infirmaryRoad].eyeX*256;
        roadEyeZ = infirmaryRoads[infirmaryRoad].eyeZ*256;
    } else if (from == Courtyard) {
        roadEyeX = x;
        roadEyeZ = z+206;
        doorRail = true;
    } else if (from == SouthHall) {
        roadEyeX = x-212;
        roadEyeZ = z;
        doorRail = true;
    } else {
        // The first eye must be in the destination room even when it
        // has no sampled entry camera.
        roadEyeX = x+5324*d->nx;
        roadEyeZ = z+5324*d->nz;
    }
    // Samples nearly on top of Harry need the shallow doorway rail.
    throughDoor = doorRail && abs(x-roadEyeX) < 1300 && abs(z-roadEyeZ) < 1300;
    if (throughDoor) {
        roadEyeX = x-1792*d->nx;
        roadEyeZ = z-1792*d->nz;
    }
}

bool playerSelectRoom(SchoolRoom from)
{
    SchoolRoom room = roomCurrent();
    ladderAge = -1;
    followingRoad = doorRail = false;
    doorView = NULL;
    if (room == SchoolStreet && from == SchoolStreet) {
        warp(-746152, -597597, 1024);
        return true;
    }
    if (room == BoilerRoom && from == SplitHeadArena) {
        playerEnterRoom(from, (RoomExit){.room = room});
        return true;
    }
    switch (room) {
    case MusicRoom:
        warp(-409605, 81765, 1024);
        return true;
    case SplitHeadArena:
        playerEnterRoom(from, (RoomExit){.room = room});
        return true;
    case TowerPassage:
        northPassageRoad = false;
        roadEyeZ = -264192;
        warp(-245760, -260915, 0);
        return true;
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
    SchoolRoom room = roomCurrent();
    for (unsigned i = 0; i < sizeof stairExits/sizeof stairExits[0]; i++) {
        const StairExit *exit = &stairExits[i];
        if (exit->from == room && abs(x - exit->triggerX) <= exit->halfWidth &&
            abs(z - exit->triggerZ) <= exit->halfDepth)
            return (RoomExit){.room = exit->to, .stairs = exit};
    }
    if (!action || roomVersion < 5) return (RoomExit){.room = room};
    // MAP1_S00 points 19 and 21 face opposite ways inside the towers.
    if ((room == ClockTower && facingEdge(-409600, -249036, 2048, 0, -1)) ||
        (room == FarClockTower && facingEdge(-573440, -242483, 2048, 0, 1)))
        return (RoomExit){.room = TowerPassage};
    if (room == FarClockTower && facingEdge(-573440, -249036, 1536, 0, -1))
        return (RoomExit){.room = OtherworldCourtyard};
    for (unsigned i = 0; i < roomDoorCount; i++) {
        const Door *d = roomDoor(i);
        if (d->room != room) continue;
        if ((d->other == SchoolLobby || d->other == SchoolStreet) && !arenaCleared()) continue;
        if (roomUsesCardDoor(room, d->other) && !slotUnlocked()) continue;
        if (facingEdge(d->x, d->z, d->halfWidth, -d->nx, -d->nz))
            return (RoomExit){.room = d->other, .arrival = roomDoorArrival(i)};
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

static struct {
    unsigned count;
    struct { int x, z; uint8_t axis, width; } points[24];
} jammedDoors[5];

bool playerLoadJammedDoors(FILE *file)
{
    char magic[4];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHJD", 4)) return false;
    for (unsigned i = 0; i < sizeof jammedDoors/sizeof jammedDoors[0]; i++) {
        unsigned count;
        if (fread(&count, sizeof count, 1, file) != 1 ||
            count > sizeof jammedDoors[i].points/sizeof jammedDoors[i].points[0] ||
            fread(jammedDoors[i].points, sizeof jammedDoors[i].points[0], count, file) != count)
            return false;
        for (unsigned j = 0; j < count; j++)
            if (jammedDoors[i].points[j].axis > 3 || !jammedDoors[i].points[j].width)
                return false;
        jammedDoors[i].count = count;
    }
    return true;
}

bool playerFacingJammedDoor(void)
{
    unsigned scene;
    switch (roomCurrent()) {
    case SchoolLobby: case FirstFloor: case SouthHall: case NorthHall: case Infirmary:
    case Courtyard: case BasementStair: case BoilerRoom: case ClockTower: case FarClockTower: case TowerPassage:
        scene = arenaCleared() ? 4 : 0;
        break;
    case MusicRoom: case SchoolCorridor: case EastCorridor: case UpperNorthHall: case EquipmentRoom: case ChemistryLab:
        scene = 1;
        break;
    case OtherworldCourtyard: case OtherworldLobby: case OtherworldNorthHall: case OtherworldSouthHall:
    case OtherworldReception: case OtherworldSideHall: case OtherworldEastHall: case OtherworldEastLanding:
    case NorthClassroom: case SouthClassroom: case OtherworldStorage: case TeachersSouth: case TeachersNorth:
    case OtherworldWestHall: case OtherworldRestroom: case OtherworldMensRestroom:
    case OtherworldBasementStair: case OtherworldBasementStorage: case OtherworldBoilerRoom:
        scene = 2;
        break;
    case OtherworldUpperNorthHall: case OtherworldUpperSouthHall: case OtherworldUpperEastHall:
    case OtherworldUpperRestroom: case OtherworldUpperWestHall: case OtherworldLockerRoom: case RoofStairs:
    case SchoolRooftop: case OtherworldLibrary: case OtherworldLibraryReserve: case OtherworldWestClassroomNorth:
    case OtherworldWestClassroomSouth: case OtherworldEastClassroomNorth: case OtherworldEastClassroomSouth:
        scene = 3;
        break;
    default:
        return false;
    }
    // The point heading faces inward. Test the ray from the room toward the door.
    static const int8_t nx[] = {0, -1, 0, 1}, nz[] = {-1, 0, 1, 0};
    for (unsigned i = 0; i < jammedDoors[scene].count; i++) {
        unsigned axis = jammedDoors[scene].points[i].axis;
        if (facingEdge(jammedDoors[scene].points[i].x, jammedDoors[scene].points[i].z,
                       256*jammedDoors[scene].points[i].width, nx[axis], nz[axis])) return true;
    }
    return false;
}

bool playerFacingLocker(void)
{
    return roomCurrent() == OtherworldLockerRoom && facingEdge(-240844, 74956, 1536, 1, 0);
}

bool playerFacingPhone(void)
{
    // MAP1_S02 point 91 has an exclusive facing trigger before the door.
    return roomCurrent() == TeachersNorth && facingEdge(95027, 595558, 2304, 1, 0);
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

bool playerFacingPiano(void)
{
    return roomVersion < 3 || facingEdge(-408371, 81510, 3072, 1, 0);
}

bool playerFacingLobbyFan(void)
{
    // MAP1_S02 point 46 lies at the end of the fan alcove.
    return roomCurrent() == OtherworldLobby && facingEdge(409600, 583270, 4864, 0, 1);
}

bool playerFacingTowerExit(void)
{
    // The interior side of MAP1_S00 point 20 uses the closed-door message.
    return roomCurrent() == ClockTower && facingEdge(-409600, -242483, 1536, 0, 1);
}

bool playerFacingBoiler(void)
{
    // MAP1_S00 point 30 faces west across a six-sixteenths-of-a-metre edge.
    return roomCurrent() == BoilerRoom && !arenaCleared() && facingEdge(84377, -71680, 1536, -1, 0);
}

unsigned playerFacingBoilerValve(void)
{
    if (roomCurrent() != OtherworldBoilerRoom) return 0;
    // MAP1_S02 points 39 and 40 face west toward the control rings.
    if (facingEdge(247808, -241254, 1024, -1, 0)) return 1;
    return facingEdge(247808, -250265, 1024, -1, 0) ? 2 : 0;
}

bool playerFacingShotgunStall(void)
{
    // MAP1_S02 point 37.
    return roomCurrent() == OtherworldMensRestroom && facingEdge(75489, 245760, 2048, -1, 0);
}

bool playerOnBoilerLift(void)
{
    // MAP1_S02 point 41 spans six quarter-metres on each side.
    return roomCurrent() == OtherworldBoilerRoom && boilerGateOpened() &&
           abs(x-222003) <= 6144 && abs(z+245760) <= 6144;
}

bool playerFacingNotebook(void)
{
    if (roomCurrent() == BridgeControl)
        return facingEdge(-180838, 1414758, 1024, 0, -1);
    // MAP2_S01 point 10 approaches the pad from the foyer.
    if (roomCurrent() == BalkanChurch)
        return facingEdge(75120, 57180, 1024, 0, 1);
    if (roomCurrent() == GordonHouse) {
        // MAP2_S00 points 109/110 approach the same save pad from two sides.
        return facingEdge(475136, 1225113, 1280, 1, 0) ||
               facingEdge(476364, 1223680, 1024, 0, 1);
    }
    // MAP1_S00 point 89 faces east.
    return roomCurrent() == Infirmary && facingEdge(252723, 575897, 1024, 1, 0);
}

bool playerFacingTeacherDirectory(void)
{
    return roomCurrent() == SouthHall && facingEdge(548454, 75776, 1024, 0, -1);
}

bool playerFacingChurchItems(void)
{
    // MAP2_S01 point 1 uses a north-facing half-metre ray at the altar.
    return roomCurrent() == BalkanChurch && facingEdge(81305, 97894, 1024, 0, 1);
}

bool playerFacingDrawbridge(void)
{
    return roomCurrent() == BridgeControl && facingEdge(-171212, 1417216, 2048, 1, 0);
}

bool playerFacingChemical(void)
{
    // MAP1_S01 point 13 faces west across a 0.75-metre shelf segment.
    return facingEdge(-413696, 411238, 1536, -1, 0);
}

bool playerFacingHand(void)
{
    // MAP1_S01 point 12 faces north across the lab bench.
    return roomHasHand() && facingEdge(-242483, 406323, 1536, 0, 1);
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

bool playerFacingSlot(void)
{
    // MAP1_S02 point 26 is the west wall of reception.
    return roomCurrent() == OtherworldReception && facingEdge(229376, 79052, 2304, -1, 0);
}

bool playerFacingScatteredCards(void)
{
    return facingEdge(569344, 407961, 2304, 1, 0) ||
           facingEdge(571801, 405504, 2304, 0, 1);
}

DrainPoint playerFacingRoofDrain(void)
{
    if (roomCurrent() != SchoolRooftop) return NoDrainPoint;
    // MAP1_S03 points 17/18 face the key. Points 19/20 face the plug hole.
    if (!(roofDrainFlags() & ClassroomKeyTaken) &&
        (facingEdge(-68812, -72089, 1280, 0, -1) ||
         facingEdge(-69632, -71680, 768, -1, 0)))
        return HangingKeyDrain;
    if (facingEdge(-42598, -72089, 2048, 0, -1) ||
        facingEdge(-42598, -72089, 2048, 1, 0))
        return RubberBallDrain;
    return NoDrainPoint;
}

bool playerFacingRoofValve(void)
{
    // MAP1_S03 point 21 faces the valve on the railing.
    return roomCurrent() == SchoolRooftop && facingEdge(-43008, -52838, 1536, 1, 0);
}

TowerPoint playerFacingTower(void)
{
    if (roomCurrent() != Courtyard) return NoTowerPoint;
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
    point->playerHealth = harryHealth;
    point->healthSaturation = healthSaturation;
}

int playerHealth(void) { return harryHealth; }

bool playerUseMedicine(ItemId item)
{
    int healing;
    switch (item) {
    case ItemHealthDrink: healing = 40*4096; break;
    case ItemFirstAidKit: healing = 80*4096; break;
    case ItemAmpoule: healing = MaxPlayerHealth; break;
    default: return false;
    }
    if (harryHealth <= 0 || !inventoryRemove(item, 1)) return false;
    harryHealth += healing;
    if (harryHealth > MaxPlayerHealth) harryHealth = MaxPlayerHealth;
    if (item == ItemAmpoule) healthSaturation = AmpouleDuration;
    return true;
}

void playerRestorePose(const GameState *point)
{
    warp(point->x, point->z, point->yaw);
    infirmaryRoad = 0;
    updateInfirmaryCamera();
}

void playerStartSchool(const GameState *point)
{
    doorView = NULL;
    doorRail = followingRoad = false;
    harryHealth = point ? point->playerHealth : MaxPlayerHealth;
    healthSaturation = point ? point->healthSaturation : 0;
    hurtVelocity = 0;
    if (point) playerRestorePose(point);
    else warp(-409605,81765,1024);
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
    int height = -view->y/2;
    gluLookAtf32((view->x-origin)/2, height, (originZ-view->z)/2,
                 (view->watchX-origin)/2, -view->watchY/2,
                 (originZ-view->watchZ)/2, up.x, up.y, up.z);
    return height;
}

static int setCameraPose(const CameraPose *view, int origin, int originZ)
{
    return setCameraPoseUp(view, origin, originZ, (CameraVector){0,4096,0});
}

static int cameraAngle(int side, int forward)
{
    int a = abs(side), b = abs(forward);
    if (!a && !b) return 0;
    int angle = a > b ? degreesToAngle(90)-atanLerp(b*4096/a) : atanLerp(a*4096/b);
    if (forward < 0) angle = degreesToAngle(180)-angle;
    return side < 0 ? -angle : angle;
}

static int setEntryView(CameraPose view, int origin, int originZ, int ground, bool sampled)
{
    CameraVector search;
    if (cameraSearch && roadIndex != CameraNoRoad &&
        cameraFarWatch(&cameraRoads[cameraOverlay].roads[roadIndex], (CameraVector){x, ground, z}, NULL,
                       sinLerp(yaw*8), cosLerp(yaw*8), &search)) {
        view.watchX = search.x;
        view.watchY = search.y;
        view.watchZ = search.z;
        return setCameraPose(&view, origin, originZ);
    }
    if (!roomEntry) return setCameraPose(&view, origin, originZ);
    if (sampled) {
        // Keep the sample's composition at rest and move its watch
        // target with the player from the first input.
        view.watchX += x-entryX + sinLerp(yaw*8)-sinLerp(entryYaw*8);
        view.watchZ += z-entryZ + cosLerp(yaw*8)-cosLerp(entryYaw*8);
    }
    // Match vcAdjCamOfsAngByCharaInScreen at arrivals. Frame the head
    // inside the gameplay frustum while allowing the feet below it.
    int dx = (view.watchX-view.x)/16, dz = (view.watchZ-view.z)/16;
    int px = (x-view.x)/16, pz = (z-view.z)/16;
    int watchDistance = 16*sqrt32(dx*dx + dz*dz);
    int playerDistance = 16*sqrt32(px*px + pz*pz);
    if (watchDistance && playerDistance) {
        int heading = cameraAngle(dx, dz);
        int actor = cameraAngle(px, pz);
        int offset = ((heading-actor+16384)&32767)-16384;
        int side = degreesToAngle(30);
        if (abs(offset) > side) {
            heading = actor+limitToRoad(offset, -side, side);
            view.watchX = view.x + (watchDistance*sinLerp(heading) >> 12);
            view.watchZ = view.z + (watchDistance*cosLerp(heading) >> 12);
        }
        int pitch = cameraAngle(view.watchY-view.y, watchDistance);
        int head = cameraAngle(ground-6400-view.y, playerDistance);
        int vertical = degreesToAngle(24);
        int framed = limitToRoad(pitch, head-vertical, head+vertical);
        if (framed != pitch) {
            framed = limitToRoad(framed, -degreesToAngle(75), degreesToAngle(75));
            view.watchY = view.y + watchDistance*sinLerp(framed)/cosLerp(framed);
        }
    }
    return setCameraPose(&view, origin, originZ);
}

bool playerDoorCameraActive(void) { return throughDoor || arrivalRail.active; }

bool playerLoadCameraRoads(FILE *file)
{
    static const MapOverlay overlays[] = {
        MapSchoolGround, MapSchoolUpper, MapOtherworldGround, MapOtherworldUpper,
        MapSchoolBoss, MapSchoolRestored, MapOldTown, MapChurch
    };
    for (unsigned i = 0; i < sizeof overlays/sizeof overlays[0]; i++) {
        MapOverlay map = overlays[i];
        if (fseek(file, 0, SEEK_SET) || !cameraLoadRoads(file, map, &cameraRoads[map])) return false;
    }
    return true;
}

int playerSetCamera(void)
{
    // vcMakeNormalWatchTgtPos / vcSetWatchTgtXzPos, small chase road.
    // Its one-metre watch circle extends away from the room camera whenever
    // the distance to Harry is below four metres.
    SchoolRoom room = roomCurrent();
    bool classroom = roomIsClassroom(room);
    bool reception = room == OtherworldReception;
    bool corridor = classroom || reception || roomIsTeachersRoom(room) || roomIsLibrary(room) ||
                    room == SchoolCorridor || room == SouthHall || room == NorthHall ||
                    room == UpperNorthHall || room == OtherworldNorthHall || room == OtherworldLobby || room == SchoolLobby ||
                    room == OtherworldSideHall || room == OtherworldEastHall || room == OtherworldUpperEastHall ||
                    room == OtherworldEastLanding ||
                    room == OtherworldSouthHall || room == OtherworldWestHall ||
                    room == OtherworldUpperWestHall || room == OtherworldStorage || room == OtherworldBasementStorage ||
                    room == OtherworldUpperNorthHall || room == OtherworldUpperSouthHall;
    bool equipment = room == EquipmentRoom;
    bool stairwell = room == EastCorridor || room == FirstFloor || room == BasementStair ||
                     room == OtherworldBasementStair || room == RoofStairs;
    bool boiler = room == BoilerRoom;
    bool infirmary = room == Infirmary;
    bool courtyard = room == Courtyard || room == OtherworldCourtyard || room == SchoolRooftop;
    bool lab = room == ChemistryLab;
    int ground = collisionFloor(x, z).height;
    RoomOrigin roomOffset = roomOrigin();
    int origin = roomOffset.x, originZ = roomOffset.z;
    if (otherworldIntroActive()) {
        CameraPose view = otherworldIntroView();
        return setCameraPose(&view, origin, originZ);
    }
    if (boilerReturnActive()) {
        CameraPose view = boilerReturnView();
        return setCameraPose(&view, origin, originZ);
    }
    if (dahliaActive()) {
        CameraPose view = dahliaView();
        return setCameraPose(&view, origin, originZ);
    }
    if (churchBellActive()) {
        static const CameraPose view = {436551, -14827, 185262, 447242, -5611, 176947};
        return setCameraPose(&view, origin, originZ);
    }
    if (slotActive()) {
        static const CameraPose view = {248176, -3399, 75120, 232529, -5939, 79216};
        return setCameraPose(&view, origin, originZ);
    }
    CameraPose phone;
    if (phoneView(&phone)) return setCameraPose(&phone, origin, originZ);
    CameraPose valve;
    if (roofValveView(&valve)) return setCameraPose(&valve, origin, originZ);
    if (boilerGateView(&valve)) return setCameraPose(&valve, origin, originZ);
    if (shotgunStallView(&valve)) return setCameraPose(&valve, origin, originZ);
    if (room == BridgeControl) {
        // Keep the camera on the interior side of the original control-room road.
        int eyeX = limitToRoad(x-6755, -191600, -179810);
        int eyeZ = limitToRoad(z-2014, 1413700, 1420500);
        CameraPose view = {eyeX, -22009, eyeZ, eyeX+13696, -13593, eyeZ+3072};
        return setEntryView(view, origin, originZ, ground, false);
    }
    if (room == BalkanChurch) {
        int across = abs(x-81920), along = abs(z-97894);
        if (chancelView) chancelView = across <= 4916 && along <= 4097;
        else chancelView = !pickupHidden(DrawbridgeKey) && across < 2867 && along < 2048;
        if (chancelView) {
            static const CameraPose altar = {80158, -11919, 97935, 84746, 3768, 99205};
            return setCameraPose(&altar, origin, originZ);
        }
        // The shallow entry road gives way to the fixed central aisle.
        if (z < 15*4096) {
            CameraPose entrance = {71424, -18432, 62464, x-3317, -5280, z+4160};
            return setEntryView(entrance, origin, originZ, ground, false);
        }
        int eyeZ = limitToRoad(z-9830, 55296, 97894);
        if (z >= 21*4096) eyeZ = limitToRoad(z-8192, 77824, 96256);
        CameraPose aisle = {81920, -6656, eyeZ, x, -2048, z+8192};
        return setEntryView(aisle, origin, originZ, ground, false);
    }
    if (room == GordonYard) {
        bool house = x >= 60*4096+2048;
        CameraPose view = house ? (CameraPose){239616, -10240, 1555200, x+2048, ground-2816, z} :
                                  (CameraPose){257536, -10496, 1548544, x+8708, ground-2816, z+930};
        return setEntryView(view, origin, originZ, ground, false);
    }
    if (room == GordonHouse) {
        // MAP2_S00's fixed east door, long hall and save-table roads.
        if (x >= 514048) {
            static const CameraPose exit = {514816, -17408, 1215488, 517632, -1728, 1219296};
            return setEntryView(exit, origin, originZ, ground, true);
        }
        CameraPose view = x < 473088 ? (CameraPose){479232, -10240, 1219584, x+4096, -2816, z} :
                          x < 491520 ? (CameraPose){475520, -7168, 1233152, x, -2867, z} :
                          (CameraPose){x-12288, -8602, 1216921, x+4096, -2867, z};
        return setEntryView(view, origin, originZ, ground, false);
    }
    if (room == SchoolStreet && !nearSchoolDoors()) {
        if (x > -596000 && x < -579584 && abs(z+609894) < 10240) {
            static const CameraPose exit = {-559104, -13113, -609555, -581654, -2464, -610015};
            return setEntryView(exit, origin, originZ, ground, true);
        }
        if (x > -185*4096 && x < -170*4096 && z >= -603341 && z < -589414) {
            // The gate at the east end of the alley has its own event roads.
            static const CameraPose gate[] = {
                {-712192, -4352, -598016, -728576, -4352, -598016},
                {-731904, -7936, -596992, -716016, -3968, -596992}
            };
            return setEntryView(gate[x >= -176*4096], origin, originZ, ground, true);
        }
        CameraPose view = {roadEyeX, ground-11141, roadEyeZ,
                           x+sinLerp(yaw*8), ground-2048, z+cosLerp(yaw*8)};
        return setEntryView(view, origin, originZ, ground, false);
    }
    if (room == SchoolStreet) {
        // MAP2_S00 holds on the doors, then crosses the walkway before
        // tracking behind Harry. Heights follow the original ramp planes.
        enum { DoorRoad = -1162958, PathRoad = -1139295, ChaseRoad = -1119858 };
        static const CameraPose roads[] = {
            {-1142784, -8964, -740217, -1165322, 2048, -740574},
            {-1126642, -8785, -733487, -1145120, 1950, -749288},
            {-1131624, -8664, -737584, -1089623, 4792, -745796}
        };
        unsigned road = x > PathRoad;
        int from = road ? PathRoad : DoorRoad;
        int to = road ? ChaseRoad : PathRoad;
        int blend = (limitToRoad(x, from, to)-from)*4096/(to-from);
        const CameraPose *a = &roads[road], *b = a+1;
        int forward = x > ChaseRoad ? x-ChaseRoad : 0;
        int lateral = z+740556;
        CameraPose view = {
            a->x + ((b->x-a->x)*blend >> 12) + forward,
            (x < DoorRoad ? -8601 : a->y + ((b->y-a->y)*blend >> 12)) + ground,
            a->z + ((b->z-a->z)*blend >> 12) + lateral,
            a->watchX + ((b->watchX-a->watchX)*blend >> 12) + forward,
            a->watchY + ((b->watchY-a->watchY)*blend >> 12) + ground,
            a->watchZ + ((b->watchZ-a->watchZ)*blend >> 12) + lateral
        };
        return setEntryView(view, origin, originZ, ground, false);
    }
    if (room == SplitHeadArena) {
        CameraPose view = arenaView();
        if (arenaAim.active) view = cameraAimView((CameraVector){view.x, view.y, view.z}, &arenaAim);
        return setCameraPose(&view, origin, originZ);
    }
    if (room == OtherworldMensRestroom) {
        // The straight MAP1_S02 chase rail reverses as Harry crosses it.
        CameraPose view = {84422, -8192, 245760, 96153, -2816, z+(z-245760)*3/4};
        if (x < 84422) {
            int eye = limitToRoad(84422+(84422-x), 84422, 89174);
            view = (CameraPose){eye, -8192, 245760, eye-20498, -2816, z};
        }
        if (x < 75776 && z >= 243712 && z <= 248628)
            view = (CameraPose){74496, -15104, 243968, 70592, 688, 245920};
        return setEntryView(view, origin, originZ, ground, false);
    }
    if (room == OtherworldBoilerRoom) {
        // MAP1_S02 fixes the yaw on either side of the two hinged doors.
        CameraPose view = {241664, -2304, -245760, 257968, -3920, -245760};
        if (x < 62*4096) view = (CameraPose){260096, -8192, -245760, 244588, -3920, -245760};
        if (x < 58*4096) {
            int eye = limitToRoad(x+14336, 235520, 264192);
            view = (CameraPose){eye, -8960, -245760, eye-15296, -3072, -245760};
        }
        return setEntryView(view, origin, originZ, ground, false);
    }
    CameraPose locker;
    if (lockerView(&locker) || lockerBodyView(&locker))
        return setCameraPose(&locker, origin, originZ);
    if (room == OtherworldLockerRoom) {
        // Map_WorldObjectsUpdate takes over the camera in the west aisle.
        if (x < -235520 && z < 88473 && (lockerFlags() & CatLockerOpened)) {
            CameraPose view = {-248340, -16957, 71352, -245760, 0, z > 75776 ? z : 75776};
            if (lockerFlags() & LockerBodyFell) {
                view = z > 76185 ? (CameraPose){-246865, -1679, z-9216, -244736, -4464, z+6758} :
                                   (CameraPose){-246374, -13516, 84049, -245678, -3481, 71106};
            }
            return setCameraPose(&view, origin, originZ);
        }
        // Use the sampled PS1 camera roads on either side of the lockers.
        CameraPose view = {-231680, -1792, 91904, x+sinLerp(yaw*8), -3072, z+cosLerp(yaw*8)};
        if (z >= 82688) view = (CameraPose){-229632, -8192, 75776, x-638, -5632, z+10574};
        if (x < -237568) view = (CameraPose){-239534, -7700, 91340, x-3604, -5038, z+2703};
        return setEntryView(view, origin, originZ, ground, false);
    }
    if (roomIsRestroom(room)) {
        // The fixed-angle roads show opposite sides of the stall partition.
        static const CameraPose views[] = {
            {78592, -5888, 88832, 94576, -4288, 85648},
            {96512, -8448, 87040, 81296, -2560, 85536}
        };
        return setEntryView(views[x < 89856], origin, originZ, ground, true);
    }
    if (room == ClockTower) {
        // Fixed road at (-99.9, -2.7, -60.3) in MAP1_S00.
        static const CameraPose view = {-409088, -11008, -246784, -411040, 5248, -246304};
        return setCameraPose(&view, origin, originZ);
    }
    if (room == FarClockTower) {
        // This MAP1_S00 road looks almost straight down. Use a horizontal
        // up vector along its bearing so GL can normalize the cross product.
        gluLookAtf32((-573184-origin)/2, 5504, (originZ+244736)/2,
                     (-573568-origin)/2, -2680, (originZ+244880)/2, -4096, 0, 1536);
        return 5504;
    }
    if (room == TowerPassage) {
        if (onLadder()) {
            static const CameraPose descent = {-231055, -23224, -226877, -231014, -7659, -221839};
            static const CameraPose ascent = {-232407, -7249, -225812, -227041, -22528, -223477};
            return setCameraPose(ladderAscending ? &ascent : &descent, origin, originZ);
        }
        if (northPassageRoad) {
            // The stationary north road looks downhill across both ramps.
            CameraPose view = {-245760, -6400 + ground/10, -252672,
                               x + sinLerp(yaw*8), ground-2304, z + cosLerp(yaw*8)};
            return setCameraPose(&view, origin, originZ);
        }
        int dx = x+248832, dz = z-roadEyeZ;
        int distance = sqrt32(dx*dx + dz*dz);
        int extra = 4*4096-distance;
        CameraPose view = {-248832, -1536, roadEyeZ,
                           x + sinLerp(yaw*8), ground-5632, z + cosLerp(yaw*8)};
        if (distance && extra > 0) {
            view.watchX += dx*extra/distance;
            view.watchZ += dz*extra/distance;
        }
        return setCameraPose(&view, origin, originZ);
    }
    if (lab && statueCamera()) {
        static const CameraPose pour = {-244162, -1679, 399278, -240025, -9379, 413163};
        return setCameraPose(&pour, origin, originZ);
    }
    if (throughDoor) {
        int dx = x-roadEyeX, dz = z-roadEyeZ;
        int distance = sqrt32(dx*dx + dz*dz);
        int extra = 4*4096-distance;
        int watchX = x + sinLerp(yaw*8), watchZ = z + cosLerp(yaw*8);
        if (distance) {
            watchX += dx*extra/distance;
            watchZ += dz*extra/distance;
        }
        CameraPose view = {roadEyeX, ground-7987, roadEyeZ, watchX, ground-2100, watchZ};
        return setCameraPose(&view, origin, originZ);
    }
    if (doorView && !followingRoad) return setEntryView(*doorView, origin, originZ, ground, true);
    if (roadCamera.active) {
        if (roadCamera.aim.active) {
            CameraPose view = cameraAimView(roadCamera.eye, &roadCamera.aim);
            if (roadCamera.aim.roll) {
                int sine = sinLerp(roadCamera.aim.roll*8), cosine = cosLerp(roadCamera.aim.roll*8);
                int heading = roadCamera.aim.yaw*8, pitch = roadCamera.aim.pitch*8;
                int tilt = (cosine*sinLerp(pitch))>>12;
                CameraVector up = {(sine*cosLerp(heading)-tilt*sinLerp(heading))>>12,
                                   (cosine*cosLerp(pitch))>>12,
                                   (sine*sinLerp(heading)+tilt*cosLerp(heading))>>12};
                return setCameraPoseUp(&view, origin, originZ, up);
            }
            return setCameraPose(&view, origin, originZ);
        }
        CameraPose view = cameraRoadWatch(roadCamera.road, roadCamera.eye,
                                         x, z, ground, sinLerp(yaw*8), cosLerp(yaw*8));
        return setEntryView(view, origin, originZ, ground, false);
    }
    int eyeX = -417792, eyeZ = 74752, eyeHeight = 6144, targetHeight = -1024;
    if (infirmary) {
        const InfirmaryRoad *r = &infirmaryRoads[infirmaryRoad];
        eyeX = r->eyeX*256;
        eyeZ = r->eyeZ*256;
        eyeHeight = -r->eyeY*128;
        targetHeight = (-r->watchY*256-ground)/2;
    } else if (lab) {
        eyeX = -254720;
        eyeZ = 419328;
        eyeHeight = 4608;
        targetHeight = 1408;
    } else if (corridor || stairwell || courtyard || equipment || boiler) {
        eyeX = roadEyeX;
        eyeZ = roadEyeZ;
        bool rail = doorRail && !followingRoad;
        // The authored southern hall road fixes the chase eye at Q4 -27.
        int chaseHeight = room == SouthHall ? 27*256 : 8600;
        bool highEye = room == OtherworldLobby || room == OtherworldStorage || room == SchoolRooftop || classroom;
        if (highEye) chaseHeight = 43*256;
        if (room == OtherworldWestClassroomNorth) chaseHeight = 34*256;
        if (room == SchoolRooftop) chaseHeight = 52*256;
        if (reception) chaseHeight = 38*256;
        if (room == OtherworldLibraryReserve) chaseHeight = 40*256;
        if (room == OtherworldLibrary) chaseHeight = 30*256;
        if (room == OtherworldBasementStair) chaseHeight = 40*256;
        if (room == SchoolLobby) chaseHeight = 48*256;
        if (boiler) chaseHeight = (z < -68403 ? 27 : 38)*256;
        eyeHeight = ((rail ? 7987 : chaseHeight)-ground)/2;
        int watchHeight = room == SchoolRooftop ? 0 : highEye ? 4096 : reception ? 5120 : 2816;
        if (room == OtherworldEastClassroomSouth || room == OtherworldEastClassroomNorth) watchHeight = 2816;
        if (room == OtherworldBasementStair) watchHeight = 6400;
        if (room == SchoolLobby) watchHeight = -2048;
        targetHeight = ((rail ? 3533 : watchHeight)-ground)/2;
        // The small road limits the camera to 2.5 metres above map origin.
        if (eyeHeight > 5120 && !highEye) eyeHeight = 5120;
    }
    int dx = x-eyeX, dz = z-eyeZ;
    int length = sqrt32(dx*dx + dz*dz);
    int extra = length < 4*4096 ? 4*4096-length : 0;
    int targetX = x + sinLerp(yaw*8), targetZ = z + cosLerp(yaw*8);
    if (length) {
        targetX += dx * extra / length;
        targetZ += dz * extra / length;
    }
    if ((corridor || stairwell || infirmary || courtyard || lab || equipment || boiler) && length && !(doorRail && !followingRoad)) {
        // vcAdjCamOfsAngByCharaInScreen keeps Harry's feet inside the
        // vertical half-angle atan(224/224)/2. Work in slopes to avoid
        // converting the ray to Euler angles and back.
        int height = eyeHeight*2+ground;
        int watchX = targetX-eyeX, watchZ = targetZ-eyeZ;
        int watchDistance = sqrt32(watchX*watchX + watchZ*watchZ);
        int drop = (int)((int64_t)watchDistance*(height-(length*1697 >> 12)) /
                         (length+(height*1697 >> 12)));
        int limit = eyeHeight-drop/2;
        if (targetHeight > limit) targetHeight = limit;
    }
    CameraPose view = {eyeX, -2*eyeHeight, eyeZ, targetX, -2*targetHeight, targetZ};
    return setEntryView(view, origin, originZ, ground, false);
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
    FirearmPose weapon = firearmPose();
    const ActorRig rig = {bones, count, 3, 2, 255};
    ActorPoseLayer layer = {{weapon.first, weapon.next, weapon.fraction}, 10, weapon.weight};
    actorBuildPoseFrom(pose, &rig, (ActorFrame){a, b, alpha}, weapon.weight ? &layer : NULL, root);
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
    return (int)(atan2f(y+2867, z-forward*16+52920)*651.89865f);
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

ARM_CODE void playerDraw(unsigned firstPalette, unsigned fog, Flashlight *lamp,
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
    int height = onLadder() ? ladderHeight : collisionFloor(x, z).height + arenaLiftDepth();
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
    if (!visible) return;
    glPushMatrix();
    glTranslatef32(((x >> 4)-(origin.x >> 4))*8, -height/2,
                   ((origin.z >> 4)-(z >> 4))*8);
    glRotateYi(-yaw*8);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT | fog);
    const ActorCorner *c = corners;
    bool armed = !receiverTexture && firearmVisible();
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
        firearmDraw(firstPalette, fog);
    }
    glPopMatrix(1);
}
