#ifndef SH1_PLAYER_H
#define SH1_PLAYER_H
#include "camera.h"
#include "actor.h"
#include "combat.h"
#include "room.h"
#include "lighting.h"
#include "player_health.h"
#include "inspection.h"
#include <stdio.h>

bool playerLoad(FILE *file);
bool playerReady(void);
int playerNoise(void);
int playerAimTime(void);
int playerMotion(int *heading);
typedef enum { PlayerMove, PlayerKneel, PlayerRise, PlayerPour, PlayerGesture, PlayerScriptedWalk, PlayerScriptedRun,
               PlayerScriptedTurnLeft, PlayerScriptedTurnRight, PlayerDrainKneel, PlayerDrainRise,
               PlayerShotgunReach, PlayerShotgunRise, PlayerBoilerDescent } PlayerAction;
bool playerLoadCameraRoads(FILE *file);
bool playerLoadGesture(FILE *file, unsigned count, unsigned rateTenths, unsigned blend);
bool playerLoadChurchAnimation(FILE *file);
void playerChurchFrame(unsigned animation, unsigned frame);
void playerChurchFinish(CameraPose scene);
void playerSceneMotion(ActorFrame motion, int height);
void playerScriptedPose(int worldX, int worldZ, int heading);
void playerFinishOtherworld(const CameraMotion *scene);
void playerEnterChurchBell(void);
bool playerTick(int turn, int walk, PlayerAction action);
typedef struct {
    int turn, walk, sidestep;
    bool run, jump, quickTurn, search, struggle, aiming;
} PlayerMoveInput;
bool playerFreeMove(PlayerMoveInput input);
bool playerFinishInput(bool available, bool action);
bool playerLoadMovement(FILE *file);
void playerMelee(const MeleeStrike *strike);
bool playerGunInput(bool aim, bool trigger, int turn);
void playerFireWeapon(const CombatFirearm *firearm);
bool playerCombatLocked(void);
bool playerGameOverReady(void);
bool playerLoadHitReactions(FILE *file);
bool playerLoadFootReactions(FILE *file);
void playerFallBackward(void);
bool playerLoadArenaDamage(FILE *file);
uint8_t *playerReadEnemyDamage(FILE *file);
void playerInstallEnemyDamage(const uint8_t *motion);
void playerHoldMatch(bool held);
bool playerMatchHandQ8(CameraVector *point);
void playerStart(const GameState *point, bool newSession);
bool playerStopped(void);
void playerStopMovement(void);
bool playerActionDone(PlayerAction action);
bool playerFacingPoint(int worldX, int worldZ);
bool playerFacingMapEdge(int x, int z, unsigned heading, unsigned width);
void playerWarpForMedal(void);
void playerWarpForPour(void);
bool playerLoadPour(FILE *file);
bool playerLoadLadder(FILE *file, bool ascent);
bool playerStartAscent(void);
bool playerLadderActive(void);
void playerLadderCancel(void);
bool playerLadderTick(bool skip, RoomId *arrival);
enum { LadderRevealVBlanks = 46 };
bool playerOnBoilerLift(void);
bool playerLoadBoilerDescent(FILE *file);
bool playerLoadSlot(FILE *file);
void playerWarpForSlot(void);
void playerSlotFrame(unsigned frame, unsigned blend);
void playerFinishSlot(void);
bool playerLoadLockerAnimation(FILE *file);
void playerBeginLocker(void);
void playerBeginLockerFall(void);
void playerFinishLockerCamera(CameraPose scene);
bool playerInLockerBodyTrigger(void);
void playerLockerFrame(bool hold, unsigned frame, unsigned blend);
bool playerLoadPhoneAnimation(FILE *file);
void playerPhoneFrame(bool hang, unsigned frame, unsigned blend);
int playerRoadHeading(void);
const CameraPose *playerView(void);
CameraVector playerHeadPosition(int offsetQ8);
void playerSetMapCamera(const CameraPose *view, int projection);
int playerSpeedAlong(int direction);
bool playerAdvanceSceneEye(CameraVector target, const CameraMoveParams *params, int dt);
void playerResumeSceneCamera(CameraPose scene, int previousHeading, int dt, int eventRate);
void playerContinueSceneCamera(CameraPose scene, int previousHeading, int exclusionRadius, int dt);
void playerFinishArenaIntro(bool skipped);
void playerFinishPhone(bool skipped, int previousHeading, CameraPose scene);
bool playerFacingScatteredCards(void);
TowerPoint playerFacingTower(void);
bool playerLoadDrainAnimation(FILE *file);
bool playerLoadShotgunAnimation(FILE *file);
enum { ValveFrames = 48 };
bool playerLoadValveAnimation(FILE *file);
void playerBeginValve(void);
void playerValveFrame(unsigned frame, unsigned blend);
int playerValveHandAngle(void);
void playerSavePose(GameState *point);
void playerRestorePose(const GameState *point);
typedef struct StairExit StairExit;
typedef struct {
    RoomId room;
    const StairExit *stairs;
    const Door *source;
    const Door *arrival;
    RoomSoundPair soundPair;
} RoomExit;
RoomExit playerDestination(bool action);
void playerEnterRoom(RoomId from, const StairExit *stairs, const RoomArrival *arrival);
unsigned playerRoadLight(void);
bool playerDoorCameraActive(void);
int playerCameraEventProjection(void);
CameraPose playerAutomaticCamera(CameraVector *up);
bool playerDraw(unsigned firstPalette, unsigned fog, Flashlight *lamp, CombatBeam *beam, PropGlow *glow,
                unsigned receiverTexture, unsigned receiverPalette, bool visible);

#endif
