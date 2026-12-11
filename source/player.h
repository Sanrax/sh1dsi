#ifndef SH1_PLAYER_H
#define SH1_PLAYER_H
#include "camera.h"
#include "combat.h"
#include "room.h"
#include "lighting.h"
#include "game_state.h"
#include "inspection.h"
#include <stdio.h>

bool playerLoad(FILE *file);
bool playerReady(void);
typedef enum { PlayerMove, PlayerKneel, PlayerRise, PlayerPour, PlayerLookAround, PlayerScriptedWalk,
               PlayerScriptedTurnLeft, PlayerScriptedTurnRight, PlayerDrainKneel, PlayerDrainRise,
               PlayerShotgunReach, PlayerShotgunRise, PlayerBoilerDescent } PlayerAction;
bool playerLoadCameraRoads(FILE *file);
bool playerLoadCourtyardLook(FILE *file);
bool playerLoadChurchAnimation(FILE *file);
void playerChurchFrame(unsigned animation, unsigned frame);
void playerChurchFinish(CameraPose scene);
void playerScriptedPose(int worldX, int worldZ, int heading);
void playerFinishOtherworld(bool skipped, CameraPose sceneView, CameraVector sceneTarget);
void playerEnterChurchBell(void);
bool playerTick(int turn, int walk, PlayerAction action);
typedef struct {
    int turn, walk, sidestep;
    bool run, quickTurn, search, struggle;
} PlayerMoveInput;
bool playerFreeMove(PlayerMoveInput input);
bool playerLoadMovement(FILE *file);
void playerFireWeapon(const CombatFirearm *firearm);
bool playerCombatLocked(void);
bool playerGameOverReady(void);
bool playerLoadArenaDamage(FILE *file);
uint8_t *playerReadEnemyDamage(FILE *file);
void playerInstallEnemyDamage(const uint8_t *motion);
void playerStartSchool(const GameState *point);
bool playerStopped(void);
void playerStopMovement(void);
bool playerActionDone(PlayerAction action);
bool playerFacingPoint(int worldX, int worldZ);
bool playerLoadJammedDoors(FILE *file);
bool playerFacingJammedDoor(void);
void playerWarpForMedal(void);
void playerWarpForPour(void);
bool playerLoadPour(FILE *file);
bool playerLoadLadder(FILE *file, bool ascent);
bool playerStartAscent(void);
bool playerLadderActive(void);
void playerLadderCancel(void);
bool playerLadderTick(bool skip, SchoolRoom *arrival);
enum { LadderRevealVBlanks = 46 };
bool playerFacingPiano(void);
bool playerFacingNotebook(void);
bool playerFacingChurchItems(void);
bool playerFacingDrawbridge(void);
bool playerFacingTeacherDirectory(void);
bool playerFacingBoiler(void);
unsigned playerFacingBoilerValve(void);
bool playerOnBoilerLift(void);
bool playerLoadBoilerDescent(FILE *file);
bool playerFacingTowerExit(void);
bool playerFacingLobbyFan(void);
bool playerFacingChemical(void);
bool playerFacingHand(void);
bool playerFacingCard(void);
bool playerFacingRubberBall(void);
bool playerFacingSlot(void);
bool playerLoadSlot(FILE *file);
void playerWarpForSlot(void);
void playerSlotFrame(unsigned frame, unsigned blend);
void playerFinishSlot(void);
bool playerFacingPhone(void);
bool playerFacingLocker(void);
bool playerLoadLockerAnimation(FILE *file);
void playerBeginLocker(void);
void playerBeginLockerFall(void);
void playerFinishLockerCamera(CameraPose scene);
bool playerInLockerBodyTrigger(void);
void playerLockerFrame(bool hold, unsigned frame, unsigned blend);
bool playerLoadPhoneAnimation(FILE *file);
void playerPhoneFrame(bool hang, unsigned frame, unsigned blend);
int playerRoadHeading(void);
bool playerAdvanceSceneEye(CameraVector target, const CameraMoveParams *params, int dt);
void playerResumeSceneCamera(CameraPose scene, int previousHeading, int dt, int eventRate);
void playerContinueSceneCamera(CameraPose scene, int previousHeading, int exclusionRadius, int dt);
void playerFinishArenaIntro(bool skipped);
void playerFinishPhone(bool skipped, int previousHeading, CameraPose scene);
bool playerFacingScatteredCards(void);
TowerPoint playerFacingTower(void);
DrainPoint playerFacingRoofDrain(void);
bool playerLoadDrainAnimation(FILE *file);
bool playerLoadShotgunAnimation(FILE *file);
bool playerFacingShotgunStall(void);
bool playerFacingRoofValve(void);
enum { ValveFrames = 48 };
bool playerLoadValveAnimation(FILE *file);
void playerBeginValve(void);
void playerValveFrame(unsigned frame, unsigned blend);
int playerValveHandAngle(void);
void playerSavePose(GameState *point);
int playerHealth(void);
bool playerUseMedicine(ItemId item);
void playerRestorePose(const GameState *point);
typedef struct StairExit StairExit;
typedef struct {
    SchoolRoom room;
    const StairExit *stairs;
    const Door *source;
    const Door *arrival;
    RoomSoundPair soundPair;
} RoomExit;
RoomExit playerDestination(bool action);
void playerEnterRoom(SchoolRoom from, RoomExit exit);
bool playerDoorCameraActive(void);
int playerCameraEventProjection(void);
int playerSetCamera(void);
void playerDraw(unsigned firstPalette, unsigned fog, Flashlight *lamp,
                unsigned receiverTexture, unsigned receiverPalette, bool visible);

#endif
