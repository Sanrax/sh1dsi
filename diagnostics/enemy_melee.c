// Replay USA 1.1 Grey Child attack poses against the native melee evaluator.
#include "actor.h"
#include "combat.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { Bones = 16, Hand = 6, Frames = 507, FrameBytes = 138 };
static ActorBone bones[Bones];
static int8_t motion[Frames][FrameBytes];
static const CombatMelee slash = {2867,3686,15,62,65,{819,819,0},true};
static const CombatMelee grab = {1228,2457,0,472,477,{1638,1638,0},false};

int sinLerp(int angle) { return lround(sin(angle*(6.283185307179586/32768))*4096); }
int cosLerp(int angle) { return sinLerp(angle+8192); }
unsigned sqrt32(unsigned value) { return (unsigned)sqrt(value); }

static unsigned angularError(int first, int second)
{
    return abs(((first-second+2048)&4095)-2048);
}

static CombatAim handAim(CombatPoint actor, int yaw, int time, CombatPoint origin)
{
    assert(time >= 0 && time/4096+1 < Frames);
    int sine = sinLerp(yaw*8), cosine = cosLerp(yaw*8);
    ActorMatrix root = {.r = {{cosine,0,sine},{0,4096,0},{-sine,0,cosine}},
                        .t = {actor.x>>4,actor.y>>4,actor.z>>4}};
    const ActorRig rig = {bones, Hand+1, 3, 1, 0};
    ActorMatrix pose[Hand+1];
    actorBuildPoseFrom(pose, &rig, (ActorFrame){motion[time>>12],motion[(time>>12)+1],time&4095}, NULL, &root);
    const int16_t blade[3] = {-5,33,37};
    const ActorMatrix *hand = &pose[Hand];
    return combatAimAt(origin, (CombatPoint){16*(hand->t[0]+actorDot(hand->r[0],blade)),
                                            16*(hand->t[1]+actorDot(hand->r[1],blade)),
                                            16*(hand->t[2]+actorDot(hand->r[2],blade))});
}

static bool obstruction(CombatPoint from, CombatPoint to)
{
    assert(!from.x && !from.z && !to.x && to.z == 3000);
    assert(from.y == -2867 && to.y == from.y);
    return true;
}

static void testSweep(void)
{
    CombatCylinder target = {0,3200,-6553,0,200};
    CombatAim left = {{0,-2867,0},-512,1024}, right = {left.origin,512,1024}, center = {left.origin,0,1024};
    CombatSwing swing = {0};
    uint32_t random = 7;
    int first = slash.first*4096, last = slash.last*4096;
    assert(!combatMelee(&slash, &swing, first-1, left, &target, NULL, &random).stagger && !swing.active);
    assert(!combatMelee(&slash, &swing, first, left, &target, NULL, &random).stagger && random == 7);
    CombatContact hit = combatMelee(&slash, &swing, first+4096, right, &target, NULL, &random);
    assert(hit.stagger && hit.damage > 4470 && hit.damage < 5761 && random == 1025555898);
    assert(!combatMelee(&slash, &swing, last, center, &target, obstruction, &random).stagger && swing.finished);
    assert(!combatMelee(&slash, &swing, last+4096, center, &target, NULL, &random).stagger);

    swing = (CombatSwing){0};
    target.topY = -1900;
    assert(!combatMelee(&slash, &swing, first+4096, center, &target, NULL, &random).stagger);
    target.topY = -6553;
    target.z = 2300;
    swing = (CombatSwing){0};
    random = 7;
    assert(combatMelee(&grab, &swing, grab.first*4096, center, &target, NULL, &random).stagger);
    assert(swing.finished && random == 1025555898);
}

static void readAsset(const char *path)
{
    FILE *file = fopen(path, "rb");
    uint8_t header[24];
    assert(file && fread(header, sizeof header, 1, file) == 1 && !memcmp(header,"SHEF",4));
    assert(fseek(file, 16*(header[12]+256L*header[13]), SEEK_CUR) == 0);
    assert(fread(bones, sizeof bones, 1, file) == 1 && fread(motion, sizeof motion, 1, file) == 1);
    assert(fclose(file) == 0);
}

static unsigned trace(const char *path, unsigned *swipes, unsigned *grabs, unsigned *maxError)
{
    FILE *file = fopen(path, "r");
    assert(file);
    char line[768];
    struct {
        CombatSwing swing;
        CombatPoint actor;
        int frame, age, yaw, weapon;
        bool hit;
    } slot[2] = {0};
    unsigned count = 0;
    uint32_t random = 7;
    while (fgets(line, sizeof line, file)) {
        if (!strncmp(line, "npc ", 4)) {
            int id, x, y, z, yaw;
            if (sscanf(line+4, "%*d %*d %*d %d %*d %*d %*d %d %d %d %d", &id,&x,&y,&z,&yaw) == 5 &&
                id >= 2 && id <= 3) {
                slot[id-2].actor = (CombatPoint){x,y,z};
                slot[id-2].yaw = yaw;
            }
        }
        if (strncmp(line, "melee ", 6)) continue;
        char *col = line+6;
        int value[40];
        for (unsigned n = 0; n < sizeof value/sizeof *value; n++) {
            char *next;
            value[n] = strtol(col, &next, 10);
            assert(next != col);
            col = next;
        }
        int id = value[1]-2;
        assert(id == 0 || id == 1);
        int weapon = value[2], time = value[4], age = value[0], phase = value[3];
        int start = weapon == 48 ? 50+value[39] : 461;
        int check = time-start*4096;
        const CombatMelee *attack = weapon == 48 ? &slash : &grab;
        if (weapon != slot[id].weapon || time < slot[id].frame || age-slot[id].age > 8) {
            slot[id].swing = (CombatSwing){0};
            slot[id].hit = false;
            slot[id].frame = -1;
        }
        slot[id].age = age;
        slot[id].weapon = weapon;
        if (time == slot[id].frame || slot[id].swing.finished) continue;
        int shifted = weapon == 48 ? time-value[39]*4096 : time;
        // VBlank can interrupt the combat tick after publishing the new animation time.
        if ((phase == 1 && shifted >= attack->first*4096) || (phase == 3 && value[5] != check))
            continue;
        slot[id].frame = time;
        CombatAim aim = {{value[12],value[13],value[14]},value[7],value[8]};
        if (weapon == 48 && phase != 1) {
            CombatAim hand = handAim(slot[id].actor, slot[id].yaw, time, aim.origin);
            unsigned yaw = angularError(aim.yaw, hand.yaw), pitch = angularError(aim.pitch, hand.pitch);
            if (yaw > *maxError) *maxError = yaw;
            if (pitch > *maxError) *maxError = pitch;
            aim = hand;
        }
        CombatCylinder target = {value[30]+value[33],value[32]+value[34],value[31]+value[35],
                                 value[31]+value[36],value[37]};
        CombatContact result = combatMelee(attack, &slot[id].swing, shifted, aim,
                                           &target, NULL, &random);
        slot[id].hit |= result.stagger;
        if (slot[id].hit != (value[6] == -1)) {
            fprintf(stderr, "%s VBlank %d attack %d frame %d native=%d PS1=%d\n",
                    path, age, weapon, time, slot[id].hit, value[6] == -1);
            exit(1);
        }
        if (result.stagger && weapon == 48) (*swipes)++;
        if (result.stagger && weapon == 49) {
            assert(!result.damage && slot[id].swing.finished);
            (*grabs)++;
        }
        count++;
    }
    assert(fclose(file) == 0);
    return count;
}

int main(int argc, char **argv)
{
    assert(argc >= 3);
    testSweep();
    readAsset(argv[1]);
    unsigned count = 0, swipes = 0, grabs = 0, maxError = 0;
    for (int i = 2; i < argc; i++) count += trace(argv[i], &swipes, &grabs, &maxError);
    assert(swipes && grabs && maxError <= 12);
    printf("Matched contacts in %u PS1 attack samples (%u swipe and %u grab hits). Maximum blade aim error %u Q12 angle units.\n",
           count, swipes, grabs, maxError);
}
