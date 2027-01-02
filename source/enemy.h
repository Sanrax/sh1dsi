#ifndef SH1_ENEMY_H
#define SH1_ENEMY_H

#include "camera.h"
#include "combat.h"
#include "lighting.h"

// Load a room's species assets into an empty encounter.
bool enemyLoad(FILE *const files[], unsigned count, MapOverlay map, unsigned group);
void enemySpawnOnEntry(int x, int z);
void enemyUnload(void);
// Hand an actor back to simulation at the end of a scripted track.
bool enemyReleaseSlot(unsigned slot, CameraVector position, int yaw);
void enemyDraw(unsigned fog, const Flashlight *lamp);
void enemyMovePlayer(int *x, int *z, int dx, int dz, int floor);
CombatContact enemyTick(int *x, int *z, int yaw, int dt, bool targetable, bool struggle);
void enemySoundTick(int playerX, int playerZ, const CameraPose *view, int dt);
bool enemyGrabbed(void);
bool enemyGrabFromBehind(void);
int enemyGrabFacing(int playerYaw);
int enemyMeleeFacing(CombatPoint hand, int x, int z, int yaw, int dt, bool dark);
int enemyFinishTarget(CombatPoint feet, int yaw);
bool enemyFinishPosition(unsigned target, CombatPoint *position);
bool enemyMelee(const MeleeStrike *strike, CombatAim aim, CombatPoint *impact);
void enemyDropTarget(void);
int enemyGunTarget(void);
int enemyGunBearing(int x, int z);
int enemyGunSearch(GunSearch search, CombatPoint origin, int yaw, int bearing, bool automatic);
bool enemyShotTarget(const CombatFirearm *firearm, CombatPoint actor, int yaw, CombatCylinder *target);
bool enemyShot(const CombatFirearm *firearm, int x, int z, int yaw, CombatPoint *impact);
bool enemyCameraFocus(int x, int z, CameraFocus *focus);

// Nearest first. USA 1.1 tracks three candidates for two radio channels.
enum { EnemyRadioLimit = 3 };
typedef struct {
    int x, z;
    unsigned slot, distanceSquared; // Integer square metres.
} EnemyRadioSource;
unsigned enemyRadioSources(int x, int z, bool sameChunkOnly, EnemyRadioSource out[EnemyRadioLimit]);

#endif
