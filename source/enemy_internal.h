#ifndef SH1_ENEMY_INTERNAL_H
#define SH1_ENEMY_INTERNAL_H

#include <nds.h>
#include "enemy.h"

enum { EnemySlotLimit = 6, EnemySpawnLimit = 32 };

typedef enum { AimCone, AimRight, AimLeft, AimWeighted = 4, AimNearest } AimMode;
typedef struct {
    CombatPoint from;
    int yaw, current, bearing, count;
    CombatCylinder bodies[EnemySlotLimit];
    int height[EnemySlotLimit];
    bool down[EnemySlotLimit];
} AimScene;
int aimSelect(const AimScene *scene, AimMode mode, int limit, int radius);
int aimCloser(const AimScene *scene, int index);

typedef struct {
    int32_t x, z;
    uint16_t yaw;
    uint8_t slot, flags;
    int8_t difficulty;
    uint8_t scripted;
    int16_t y;
} EnemySpawn;

typedef struct {
    char magic[4];
    uint16_t vertices, batches;
    uint32_t corners;
    uint16_t count;
    uint8_t map, type;
    uint32_t soundBytes;
    uint16_t shapes, reserved;
} EnemyEncounterHeader;

typedef struct {
    EnemySpawn spawn;
    EnemyImpact impact;
    bool active;
} EnemySlot;

typedef struct EnemySpecies EnemySpecies;

typedef struct {
    const EnemySpecies *species;
    MapOverlay map;
    unsigned count;
    EnemySlot slots[EnemySlotLimit];
    EnemySpawn *spawns; // count records in the shared overlay pool.
} EnemyEncounter;

typedef struct {
    int *x, *z;
    int yaw, dt;
    bool targetable, struggle;
} EnemyPlayer;

typedef struct {
    CameraVector position;
    int watchY;
    bool alive, radioSilent;
    int16_t yaw, finishRadius; // Positive only while vulnerable on the ground.
    bool unaware, corpse;
} EnemyLocation;

struct EnemySpecies {
    uint8_t type;
    bool flying;
    bool yields; // CharaCollisionState_2, below Harry and ordinary NPCs.
    bool (*load)(FILE *file, const EnemyEncounterHeader *header, const EnemyEncounter *encounter, unsigned textureSlot);
    void (*unload)(void);
    void (*spawn)(unsigned index, const EnemySpawn *spawn);
    CombatContact (*tick)(const EnemyEncounter *encounter, unsigned index, const EnemyPlayer *player,
                          bool grabInProgress);
    CombatCylinder (*bodyShape)(unsigned index);
    CombatCylinder (*hitShape)(unsigned index);
    void (*takeDamage)(unsigned index, int damage, CombatPoint source, CombatPoint impulse);
    EnemyLocation (*location)(unsigned index);
    void (*draw)(unsigned index, RoomOrigin origin, unsigned fog, unsigned color);
    // Optional per-actor effects and grab behavior.
    void (*deactivate)(unsigned index);
    void (*soundTick)(unsigned index, int playerX, int playerZ, const CameraPose *view, int dt);
    bool (*grabPending)(unsigned index);
    bool (*grabFromBehind)(unsigned index);
    int (*grabFacing)(unsigned index, int playerYaw);
    // Apply the overlay's spawn event once, before the first range scan.
    bool (*prepareSpawn)(MapOverlay map, EnemySpawn *spawn);
    // World-space target when the collision box and camera focus differ.
    int (*aimHeight)(unsigned index);
    bool (*attacking)(unsigned index);
};

bool schoolGreySpawn(MapOverlay map, EnemySpawn *spawn);
bool schoolCreeperSpawn(MapOverlay map, EnemySpawn *spawn);

extern const EnemySpecies creeperSpecies, stalkerSpecies, airScreamerSpecies, townAirSpecies, groanerSpecies;
extern uint32_t enemyRandomState;
const EnemySpecies *enemySpeciesForType(uint8_t type, bool grouped);
unsigned enemyOtherBodies(unsigned self, CombatCylinder bodies[EnemySlotLimit]);
void enemySummon(const EnemyEncounter *encounter, unsigned slot, int x, int z, unsigned step);

static inline int enemyDistance(int dx, int dz)
{
    int x = dx/16, z = dz/16;
    return 16*sqrt32(x*x+z*z);
}

static inline int enemyAngleDelta(int target, int current)
{
    return ((target-current+2048)&4095)-2048;
}

static inline int enemyDistanceQ6(int dx, int dz)
{
    int x = dx >> 6, z = dz >> 6;
    return 64*sqrt32(x*x+z*z);
}

CombatPoint enemyAhead(CombatPoint from, int angle, int distance);
int enemyHeading(unsigned self, CombatPoint player, CombatPoint from, int distance,
                 int x, int z, bool toward);
int enemyAvoid(unsigned self, CombatPoint player, CombatPoint from, int yaw, int distance);
bool enemyAttackActive(void);
bool enemySightClear(CombatPoint from, CombatPoint player, int aimY, bool flashlight);
bool enemyPathBlocked(unsigned self, CombatPoint player, CombatPoint from, CombatPoint to);
void enemyYieldToPlayer(CombatCylinder *body, CombatPoint player);
void enemySeparatePlayer(const EnemyPlayer *player, CombatCylinder body);
void enemyMoveBody(const EnemySpecies *species, unsigned index, CombatCylinder *body, int dx, int dz);
void enemyRecordDefeat(const EnemyEncounter *encounter, unsigned index);
bool enemyClaimGrab(const EnemyEncounter *encounter, unsigned index);
void enemyReleaseGrab(const EnemyEncounter *encounter, unsigned index);

#endif
