#include <assert.h>
#include <math.h>
#include "collision.h"
#include "enemy_internal.h"
#include "game_state.h"
#include "vram_layout.h"

enum { ProbeA = 201, ProbeCount = 3 };
typedef struct { int x, z, health; unsigned slot; } Probe;
static Probe probes[ProbeCount];
#ifndef ARM9
uint16_t lightingActorColor(const Flashlight *lamp, int x, int y, int z, int yaw)
{
    (void)lamp; (void)x; (void)z;
    assert(y < 0 && !yaw);
    return 0;
}
#endif
static unsigned published[ProbeCount], freed[ProbeCount];
static bool testGrab, silent[ProbeCount];
static int16_t finishRadius[ProbeCount];
static unsigned order[ProbeCount], steps;
volatile unsigned fixtureDrawMask, fixtureHitMask;
volatile unsigned fixtureTextureOffsets[ProbeCount];

#ifdef ARM9
static ActorTextureRegion regions[ProbeCount];
#endif

static bool loadProbe(unsigned id, FILE *file, const EnemyEncounter *encounter, unsigned textureSlot)
{
    if (encounter->count != 1 || fgetc(file) != (int)(ProbeA+id) ||
        fgetc(file) != EOF || ferror(file)) return false;
#ifdef ARM9
    static const uint16_t tile[16] = {0x1111,0x1111,0x1111,0x1111,0x1111,0x1111,0x1111,0x1111,
                                      0x1111,0x1111,0x1111,0x1111,0x1111,0x1111,0x1111,0x1111};
    uint16_t palette[16] = {0, id ? RGB15(0,0,31) : RGB15(31,0,0)};
    if (!uploadEnemyTexture(textureSlot, tile, sizeof tile, palette, sizeof palette, &regions[id])) return false;
    fixtureTextureOffsets[id] = regions[id].offset;
#else
    fixtureTextureOffsets[id] = textureSlot;
#endif
    published[id]++;
    return true;
}

static void drawProbe(unsigned id, RoomOrigin origin, unsigned fog, unsigned color)
{
    fixtureDrawMask |= 1u << id;
#ifdef ARM9
    const Probe *p = &probes[id];
    glPushMatrix();
    glTranslatef32((p->x-origin.x)/2, 0, (origin.z-p->z)/2);
    GFX_TEX_FORMAT = (regions[id].offset>>3) | (GL_RGB16<<26);
    GFX_PAL_FORMAT = 2*regions[id].firstPalette;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | fog);
    glColor(color);
    glBegin(GL_QUADS);
    glTexCoord2t16(0, 0);
    glVertex3v16(-700, 2000, 0);
    glTexCoord2t16(7<<4, 0);
    glVertex3v16(700, 2000, 0);
    glTexCoord2t16(7<<4, 7<<4);
    glVertex3v16(700, 0, 0);
    glTexCoord2t16(0, 7<<4);
    glVertex3v16(-700, 0, 0);
    glEnd();
    glPopMatrix(1);
#else
    (void)origin; (void)fog; (void)color;
#endif
}

static CombatContact tickProbe(const EnemyEncounter *encounter, unsigned index,
                               const EnemyPlayer *player, bool grabInProgress)
{
    unsigned id = encounter->species->type-ProbeA;
    if (steps < ProbeCount) order[steps++] = probes[id].slot;
    if (!player->targetable) return (CombatContact){.damage=4096, .fatal=true};
    if (testGrab) {
        if (player->struggle) enemyReleaseGrab(encounter, index);
        else if (!grabInProgress) enemyClaimGrab(encounter, index);
    }
    return (CombatContact){0};
}

#define PROBE_SPECIES(N) \
    static bool load##N(FILE *file, const EnemyEncounterHeader *header, const EnemyEncounter *encounter, unsigned textureSlot) \
    { (void)header; return loadProbe(N, file, encounter, textureSlot); } \
    static void unload##N(void) { freed[N]++; } \
    static void spawn##N(unsigned index, const EnemySpawn *s) \
    { (void)index; probes[N] = (Probe){s->x, s->z, 32*4096, s->slot}; } \
    static CombatCylinder hit##N(unsigned index) \
    { (void)index; return (CombatCylinder){probes[N].x, probes[N].z, -6144, 0, probes[N].health ? 700 : 0}; } \
    static void damage##N(unsigned index, int damage, CombatPoint source) \
    { (void)index; (void)source; probes[N].health = combatRemainingHealth(probes[N].health, damage); fixtureHitMask |= 1u << N; } \
    static EnemyLocation location##N(unsigned index) \
    { (void)index; return (EnemyLocation){{probes[N].x, 0, probes[N].z}, -2048-N, probes[N].health != 0, silent[N], 0, finishRadius[N]}; } \
    static void draw##N(unsigned index, RoomOrigin origin, unsigned fog, unsigned color) \
    { (void)index; drawProbe(N, origin, fog, color); } \
    static bool behind##N(unsigned index) { (void)index; return N == 1; } \
    static int facing##N(unsigned index, int yaw) { (void)index; return yaw + N; } \
    static const EnemySpecies species##N = { \
        .type = ProbeA+N, .load = load##N, .unload = unload##N, .spawn = spawn##N, .tick = tickProbe, \
        .bodyShape = hit##N, .hitShape = hit##N, .takeDamage = damage##N, .location = location##N, .draw = draw##N, \
        .grabFromBehind = N ? behind##N : NULL, .grabFacing = N ? facing##N : NULL \
    };

PROBE_SPECIES(0)
PROBE_SPECIES(1)
PROBE_SPECIES(2)

const EnemySpecies *enemySpeciesForType(uint8_t type)
{
    static const EnemySpecies *const species[] = { &species0, &species1, &species2 };
#ifdef ARM9
    if (type == stalkerSpecies.type) return &stalkerSpecies;
#endif
    return type >= ProbeA && type < ProbeA+ProbeCount ? species[type-ProbeA] : NULL;
}

#ifndef ARM9
static int obstructedZ;
static unsigned credited, fighting;
void gameRecordKill(KillType type)
{
    if (type == ShootingKill) credited++;
    else if (type == FightingKill) fighting++;
    else assert(false);
}
static uint32_t aliveSlots = UINT32_MAX;
int gameDifficulty(void) { return DifficultyNormal; }
bool gameEnemyAlive(unsigned map, unsigned slot) { return map == MapSchoolGround && (aliveSlots & (1u << slot)); }
void gameEnemyDefeat(unsigned map, unsigned slot) { assert(map == MapSchoolGround); aliveSlots &= ~(1u << slot); }
void collisionMoveActor(int *x, int *z, int dx, int dz, int floor, int radius)
{
    (void)floor;
    (void)radius;
    *x += dx;
    *z += dz;
}
void collisionMoveFlying(int *x, int *z, int dx, int dz, int bottom, int radius)
{
    collisionMoveActor(x,z,dx,dz,bottom,radius);
}
Floor collisionFloor(int x, int z) { (void)x; (void)z; return (Floor){0}; }
bool collisionBlocksLine(CombatPoint from, CombatPoint to)
{
    (void)from;
    return to.z == obstructedZ;
}
RoomOrigin roomOrigin(void) { return (RoomOrigin){0}; }
unsigned sqrt32(unsigned value) { return (unsigned)sqrt(value); }
int sinLerp(int angle) { return lround(4096*sin(angle*(2*3.141592653589793/32768))); }
int cosLerp(int angle) { return sinLerp(angle+8192); }

static FILE *probeFile(unsigned type, unsigned slot, int z, int difficulty, bool corrupt)
{
    FILE *file = tmpfile();
    assert(file);
    EnemyEncounterHeader header = {.magic = {'S','H','E','F'}, .map = MapSchoolGround, .type = type, .count = 1};
    EnemySpawn spawn = {.slot = slot, .z = z, .difficulty = difficulty};
    assert(fwrite(&header, sizeof header, 1, file) == 1 && fwrite(&spawn, sizeof spawn, 1, file) == 1);
    assert(fputc(corrupt ? 0 : (int)type, file) != EOF);
    rewind(file);
    return file;
}

int main(void)
{
    FILE *files[] = {probeFile(ProbeA,12,3*4096,DifficultyNormal,false),
                     probeFile(ProbeA+1,4,4*4096,DifficultyNormal,false),
                     probeFile(ProbeA+2,8,2*4096,DifficultyNormal,true)};
    assert(!enemyLoad(files, ProbeCount, MapSchoolGround));
    assert(published[0] == 1 && published[1] == 1 && !published[2]);
    assert(freed[0] == 1 && freed[1] == 1 && !freed[2]);
    CameraFocus focus;
    assert(!enemyCameraFocus(0, 0, &focus) && !enemyGrabbed());

    fclose(files[2]);
    files[2] = probeFile(ProbeA+2,4,2*4096,DifficultyNormal,false);
    rewind(files[0]);
    rewind(files[1]);
    assert(!enemyLoad(files, ProbeCount, MapSchoolGround));
    assert(published[0] == 1 && published[1] == 1 && !published[2]);

    fclose(files[2]);
    files[2] = probeFile(ProbeA+1,8,2*4096,DifficultyNormal,false);
    rewind(files[0]);
    rewind(files[1]);
    assert(!enemyLoad(files, ProbeCount, MapSchoolGround));
    assert(published[0] == 1 && published[1] == 1 && !published[2]);

    fclose(files[2]);
    files[2] = probeFile(ProbeA+2,8,2*4096,DifficultyNormal,false);
    rewind(files[0]);
    rewind(files[1]);
    assert(enemyLoad(files, ProbeCount, MapSchoolGround));
    assert(!enemyLoad(files, ProbeCount, MapSchoolGround));
    for (unsigned i = 0; i < ProbeCount; i++) {
        fclose(files[i]);
        assert(fixtureTextureOffsets[i] == i);
    }
    assert(!enemyCameraFocus(0, 0, &focus));
    int x = 0, z = 0;
    EnemyRadioSource sources[EnemyRadioLimit];
    assert(!enemyRadioSources(0, 0, false, sources));
    testGrab = true;
    CombatContact protectedHit = enemyTick(&x, &z, 0, 136, false, false);
    assert(!enemyGrabbed() && !protectedHit.damage && !protectedHit.fatal);
    enemyTick(&x, &z, 0, 136, true, false);
    assert(steps == ProbeCount && order[0] == 4 && order[1] == 8 && order[2] == 12);
    assert(enemyGrabbed() && enemyGrabFromBehind() && enemyGrabFacing(200) == 201);
    assert(enemyRadioSources(0, 0, true, sources) == 3);
    assert(sources[0].slot == 8 && sources[0].distanceSquared == 4 &&
           sources[1].slot == 12 && sources[2].slot == 4);
    assert(!enemyRadioSources(0, -1, true, sources));
    assert(enemyRadioSources(0, -1, false, sources) == 3);
    assert(!enemyRadioSources(0, -30*4096, false, sources));
    CombatCylinder body = {0, 8192, -6144, 0, 700};
    enemyMoveBody(&species2, 0, &body, 0, 0);
    assert(!body.x && body.z == 8192);
    enemyMoveBody(&species1, 0, &body, 0, 0);
    assert(body.x == 1400 && body.z == 8192);
    body = (CombatCylinder){0, 8192, -9000, -6145, 700};
    enemyMoveBody(&species1, 0, &body, 0, 300);
    assert(!body.x && body.z == 8492);
    silent[2] = true;
    assert(enemyRadioSources(0, 0, true, sources) == 2 && sources[0].slot == 12);
    silent[2] = false;
    testGrab = false;
    enemyDraw(0, 0);
    assert(fixtureDrawMask == 7);
    assert(enemyCameraFocus(0, 0, &focus) && focus.distance == 8192 && focus.watchY == -2050);
    const CombatFirearm gun = {.range = 6*4096, .aimRange = 6*4096, .aimAngle = 512,
                               .muzzleY = -3072, .pellets = 1, .pelletDamage = 48};
    assert(enemyShot(&gun, x, z, 0, NULL));
    assert(fixtureHitMask == 4 && enemyGrabbed());
    assert(enemyCameraFocus(0, 0, &focus) && focus.distance == 12288);
    obstructedZ = 3*4096;
    assert(enemyShot(&gun, x, z, 0, NULL));
    assert(fixtureHitMask == 6 && !enemyGrabbed());
    assert(credited == 2);
    assert(enemyRadioSources(0, 0, true, sources) == 1 && sources[0].slot == 12);
    gameEnemyDefeat(MapSchoolGround, 4);
    gameEnemyDefeat(MapSchoolGround, 8);
    x = 41*4096;
    enemyTick(&x, &z, 0, 136, true, false);
    fixtureDrawMask = 0;
    enemyDraw(0, 0);
    assert(!fixtureDrawMask);
    testGrab = true;
    x = 0;
    enemyTick(&x, &z, 0, 136, true, false);
    assert(enemyGrabbed() && !enemyGrabFromBehind() && enemyGrabFacing(200) == 200);
    assert(enemyRadioSources(0, 0, true, sources) == 1 && sources[0].slot == 12);
    CombatPoint hand = {-2048,-3072,0};
    assert(!enemyMeleeFacing(hand, -2048, 0, 0, 136, true));
    assert(!enemyMeleeFacing(hand, -2048, 0, 0, 136, false)); // occluded
    obstructedZ = 0;
    int toward = enemyMeleeFacing(hand, -2048, 0, 0, 136, false);
    assert(toward > 0 && toward < 128);
    assert(enemyMeleeFacing(hand, -2048, 0, 2048, 136, false) == 2048);
    MeleeStrike strike = {.attack={0,4096,10,1,4,{1024,1024,1024},false}, .start=true, .frame=4096};
    CombatPoint impact;
    CombatAim aim = combatAimAt((CombatPoint){0,-3072,2*4096}, (CombatPoint){0,-3072,3*4096});
    obstructedZ = probes[0].z-700;
    assert(!enemyMelee(&strike, aim, &impact));
    obstructedZ = 0;
    strike.start = false;
    strike.frame += 4096;
    assert(enemyMelee(&strike, aim, &impact) && !enemyGrabbed() && impact.z == probes[0].z);
    assert(!enemyMelee(&strike, aim, &impact) && !fighting);
    strike.start = true;
    CombatPoint feet = {0,0,probes[0].z-3000}, position;
    assert(enemyFinishTarget(feet,0) == -1);
    finishRadius[0] = 2662;
    assert(enemyFinishTarget(feet,0) == -1);
    finishRadius[0] = 3481;
    assert(enemyFinishTarget(feet,2048) == -1);
    feet.y = 1228;
    assert(enemyFinishTarget(feet,0) == -1);
    feet.y--;
    obstructedZ = probes[0].z;
    assert(enemyFinishTarget(feet,0) == -1);
    obstructedZ = 0;
    int target = enemyFinishTarget(feet,0);
    assert(target >= 0 && enemyFinishPosition(target,&position) && position.z == probes[0].z);
    assert(!enemyFinishPosition(99,&position));
    strike.finisher = true;
    assert(enemyMelee(&strike, aim, &impact));
    assert(!enemyFinishPosition(target,&position));
    assert(!enemyMelee(&strike, aim, &impact) && fighting == 1 && credited == 2);
    x = 41*4096;
    enemyTick(&x, &z, 0, 136, true, false);
    assert(!enemyGrabbed());
    enemyUnload();
    assert(!enemyGrabbed() && !enemyCameraFocus(0, 0, &focus) && freed[2] == 1);
    puts("Verified mixed slots, optional grabs, radio filtering, distance unload, respawn masks and rollback.");
    return 0;
}
#endif
