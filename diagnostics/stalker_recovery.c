// Build with section GC to exercise the real Grey Child state machine without GL.
#include <assert.h>
#include <math.h>
#include <nds.h>
#define ARM_CODE
#define TEXTURE_SIZE_128 4
#define GL_RGB16 3
#define GL_TEXTURE_COLOR0_TRANSPARENT 0
static unsigned GFX_TEX_FORMAT;
static void glPushMatrix(void) {}
static void glPopMatrix(int n) { (void)n; }
static void glRotateYi(int y) { (void)y; }
static void glTranslatef32(int x, int y, int z) { (void)x; (void)y; (void)z; }
static void glColor(unsigned color) { (void)color; }
#include "enemy_stalker.c"

uint32_t enemyRandomState;
static int difficulty;
static unsigned defeats;
int gameDifficulty(void) { return difficulty; }
Floor collisionFloor(int x, int z) { (void)x; (void)z; return (Floor){0}; }
void audioStop(int handle) { (void)handle; }
void enemyRecordDefeat(const EnemyEncounter *room, unsigned index)
{
    assert(!room && !index);
    defeats++;
}
unsigned sqrt32(unsigned value) { return sqrt(value); }
int sinLerp(int a) { return lround(sin(a*3.141592653589793/16384)*4096); }
int cosLerp(int a) { return sinLerp(a+8192); }

static void tick(Enemy *e)
{
    int dt = 137;
    recoverHealth(e,dt);
    tickDown(e,NULL,0,dt);
    assert(e->frame >= (int)clips[e->action].first*4096);
    assert(e->frame < (int)(clips[e->action].last+1)*4096);
}

int main(void)
{
    const EnemySpawn spawn = {0};
    Enemy *e = &enemies[0];
    for (difficulty = DifficultyEasy; difficulty <= DifficultyHard; difficulty++) {
        int limit = difficulty == DifficultyEasy ? 35 : difficulty == DifficultyNormal ? 50 : 100;
        stalkerSpawn(0,&spawn);
        start(e, HoldFront);
        stalkerTakeDamage(0,4096,(CombatPoint){0});
        assert(e->action == Release);
        stalkerSpawn(0,&spawn);
        stalkerTakeDamage(0,(limit-1)*4096,(CombatPoint){0,0,4096});
        assert(e->action == Patrol && !e->vulnerable);
        recoverHealth(e,137);
        assert(e->shock == (limit-1)*4096-137*20);
        stalkerTakeDamage(0,8192,(CombatPoint){0,0,4096});
        assert(e->action == Recoil && !e->shock);
        for (int rear = 0; rear <= 1; rear++) {
            CombatPoint from = {0,0,rear ? -4096 : 4096};
            stalkerSpawn(0,&spawn);
            int health = e->health;
            int damage = health-downThreshold()+24*4096;
            stalkerTakeDamage(0,damage,from);
            assert(e->action == (rear ? Trip : Fall) && e->healthLimit == health-damage/4);
            assert(stalkerLocation(0).alive && stalkerLocation(0).finishRadius == 3481);
            for (int i=0; i<82; i++) tick(e);
            assert(e->action == (rear ? Prone : Down) && !defeats);
            int hp = e->health;
            for (int i=0; i<420 && e->action != Patrol; i++) tick(e);
            if (difficulty == DifficultyEasy) {
                assert(e->health == hp && e->vulnerable);
            } else {
                assert(e->action == Patrol && !e->vulnerable && e->health > downThreshold());
                for (int i=0; i<2000; i++) recoverHealth(e,137);
                assert(e->health == e->healthLimit);
            }
            assert(!defeats);
        }
    }
    difficulty = DifficultyNormal;
    for (int rear=0; rear<=1; rear++) {
        CombatPoint from = {0,0,rear ? -4096 : 4096};
        stalkerSpawn(0,&spawn);
        stalkerTakeDamage(0,300*4096,from);
        for (int i=0; i<82; i++) tick(e);
        assert(e->vulnerable && e->health);
        stalkerTakeDamage(0,1000*4096,from);
        assert(!stalkerLocation(0).alive);
        for (int i=0; i<240; i++) tick(e);
        assert(e->action == (rear ? DeadProne : Dead));
        assert(defeats == (unsigned)rear+1 && e->health == 0);
    }
    puts("Verified stagger thresholds, both falls, recovery, permanent damage and defeat.");
}
