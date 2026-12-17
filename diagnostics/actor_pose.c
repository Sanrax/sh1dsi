// Exercise the shared animation sampler with Harry and Split Head frame layouts.
#include "actor.h"
#include <assert.h>

static void identity(int8_t *frame)
{
    frame[0] = frame[4] = frame[8] = 127;
}

int main(void)
{
    const ActorBone bones[] = {
        {-1, -1, -1, {0}}, {0, 0, 0, {0}}, {1, 1, -1, {0, 8, 0}},
    };
    const ActorRig harry = {bones, 3, 3, 2, 255};
    int8_t a[21] = {4, 50, -8}, b[21] = {8, 62, -4}, upper[21] = {0};
    identity(a+3); identity(a+12);
    identity(b+3); identity(b+12);
    identity(upper+3); identity(upper+12);
    upper[3] = 0;
    ActorMatrix pose[3];
    ActorFrame pair = {a, b, 2048};
    ActorPoseLayer overlay = {{upper, upper, 0}, 1, 2048, 0};
    actorBuildPose(pose, &harry, pair, &overlay);
    assert(pose[1].t[0] == 24 && pose[1].t[1] == -31 && pose[1].t[2] == -24);
    assert(pose[1].r[0][0] == 2032 && pose[1].r[1][1] == 4064);
    assert(pose[2].t[1] == 0 && pose[2].r[0][0] == 2016);

    // Rotating a joint changes the next bone's translation, not its own.
    static const ActorRotation turn[] = {
        {1, {{0,4096,0}, {-4096,0,0}, {0,0,4096}}}, {0}
    };
    ActorPoseLayer twist = {.extra=turn};
    actorBuildPose(pose, &harry, pair, &twist);
    assert(pose[1].t[0] == 24 && pose[1].t[1] == -31);
    assert(pose[2].t[0] == -8 && pose[2].t[1] == -31);
    assert(pose[2].r[1][0] == 4032 && pose[2].r[0][1] == -4033);

    ActorBone bossBones[] = {
        {-1, -1, -1, {0}}, {0, 0, 2, {0}}, {1, 1, 1, {0}},
    };
    ActorRig boss = {bossBones, 3, 9, 2, 0};
    int8_t fat[27] = {0, 0, 0, 4, 8, -4, 10, -8, 4};
    identity(fat+9); identity(fat+18);
    actorBuildPose(pose, &boss, (ActorFrame){fat, fat, 0}, 0);
    assert(pose[1].t[0] == 40 && pose[1].t[1] == -32 && pose[1].t[2] == 16);
    assert(pose[2].t[0] == 55 && pose[2].t[1] == -1 && pose[2].t[2] == 0);
}
