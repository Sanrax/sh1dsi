#ifndef SH1_ENEMY_INTERNAL_H
#define SH1_ENEMY_INTERNAL_H

#include <nds.h>
#include "enemy.h"

enum { EnemySlotLimit = 6 };

typedef struct {
    int32_t x, z;
    uint16_t yaw;
    uint8_t slot, flags;
    int8_t difficulty;
    uint8_t pad[3];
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
    bool active;
} EnemySlot;

typedef struct {
    MapOverlay map;
    unsigned count;
    EnemySlot slots[EnemySlotLimit];
} EnemyEncounter;

typedef struct {
    uint8_t type;
    bool (*load)(FILE *file, const EnemyEncounterHeader *header, const EnemyEncounter *encounter, unsigned textureSlot);
    void (*unload)(void);
    CombatContact (*tick)(EnemyEncounter *encounter, int *x, int *z, int yaw, int health, int dt, bool struggle);
    void (*soundTick)(const EnemyEncounter *encounter, int playerX, int playerZ, const CameraPose *view, int dt);
    CombatCylinder (*hitShape)(unsigned index);
    void (*takeDamage)(unsigned index, int damage);
    bool (*watchPoint)(unsigned index, CameraVector *position, int *height);
    void (*draw)(const EnemyEncounter *encounter, unsigned fog, unsigned color);
    bool (*grabbed)(void);
    bool (*grabFromBehind)(void);
    int (*grabFacing)(int playerYaw);
} EnemySpecies;

extern const EnemySpecies stalkerSpecies;
extern uint32_t enemyRandomState;

static inline int enemyDistance(int dx, int dz)
{
    int x = dx/16, z = dz/16;
    return 16*sqrt32(x*x+z*z);
}

static inline int enemyAngleDelta(int target, int current)
{
    return ((target-current+2048)&4095)-2048;
}

bool enemyActivateSlot(EnemyEncounter *encounter, unsigned index, int x, int z);
void enemyRecordDefeat(const EnemyEncounter *encounter, unsigned index);

#endif
