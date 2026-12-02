// Compare the framed look angles with USA 1.1 camera traces.
#include "camera.h"
#include <stdlib.h>
#include <string.h>

static unsigned angleError(int actual, int expected)
{
    return abs(((actual-expected+2048)&4095)-2048);
}

static bool compare(const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) {
        perror(path);
        return false;
    }
    char line[512];
    unsigned frame = 0, overlay = 0, room = 0, samples = 0;
    int flags = 0, dt = 0, rail = 0, horizontal, vertical;
    CameraSubject actor = {0};
    CameraPose wanted = {0};
    CameraAim previous = {0}, continuous = {0}, expected = {.active = true};
    unsigned pitchError = 0, yawError = 0;
    bool valid = true;
    while (fgets(line, sizeof line, file)) {
        if (sscanf(line, "vc %u %u %u %d %d %*d %*d %*d %d %d %d %d %d %d %d",
                   &frame, &overlay, &room, &actor.position.x, &actor.position.z, &wanted.x, &wanted.y,
                   &wanted.z, &wanted.watchX, &wanted.watchY, &wanted.watchZ, &actor.topY) == 12)
            continue;
        if (sscanf(line, "vcm %*u %*d %*d %*d %*d %*d %*d %*d %*d %*d %*d %d %d", &dt, &rail) == 2)
            continue;
        if (sscanf(line, "vcp %*u %d %d %d", &flags, &actor.position.y, &actor.speed) == 3)
            continue;
        unsigned match;
        if (sscanf(line, "vca %u %d %d %d %d %d %d", &match, &expected.pitch, &expected.yaw,
                   &expected.pitchSpeed, &expected.yawSpeed, &horizontal, &vertical) != 7 ||
            rail || overlay != CameraNormalSchoolUpper || (room != 33 && room != 39))
            continue;
        if (match != frame || horizontal != 313 || vertical != 256) {
            valid = false;
            break;
        }
        if (!previous.active) {
            previous = continuous = expected;
            continue;
        }
        if (!memcmp(&previous, &expected, sizeof expected)) continue;
        cameraTrackAim(&continuous, wanted, &actor, flags & 128, dt);
        unsigned pitch = angleError(continuous.pitch, expected.pitch);
        unsigned yaw = angleError(continuous.yaw, expected.yaw);
        if (pitch > pitchError) pitchError = pitch;
        if (yaw > yawError) yawError = yaw;
        previous = expected;
        samples++;
    }
    if (ferror(file)) valid = false;
    if (fclose(file)) valid = false;
    printf("%s: %u updates, maximum pitch error %u and yaw error %u Q12 angle units\n",
           path, samples, pitchError, yawError);
    return valid && samples && pitchError <= 3 && yawError <= 3;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s trace.log [trace.log ...]\n", argv[0]);
        return 2;
    }
    bool valid = true;
    for (int i = 1; i < argc; i++)
        if (!compare(argv[i])) valid = false;
    return !valid;
}
