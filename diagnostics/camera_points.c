// Compare the chemistry lab's authored point roads with USA 1.1.
#include "camera.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool compare(const CameraRoads *map, const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) {
        perror(path);
        return false;
    }
    CameraMotion motion = {0};
    unsigned frame = 0, count = 0, switches = 0, maxYError = 0, maxWatchError = 0;
    int x, z, heading, eyeHeading, top, bottom, road = CameraNoRoad, expected;
    int eyeX, eyeY, eyeZ, watchX, watchY, watchZ;
    CameraVector lastTarget = {0}, lastVelocity = {0};
    int lastX = 0, lastZ = 0;
    unsigned maxSettledWatchError = 0;
    char line[512];
    bool ok = true;
    while (fgets(line, sizeof line, file)) {
        unsigned row, overlay, room, enemy;
        if (sscanf(line, "vc %u %u %u %d %d %d %u %d %d %d %d %d %d %d %d %d %d",
                   &row, &overlay, &room, &x, &z, &heading, &enemy, &expected, &eyeX, &eyeY, &eyeZ,
                   &watchX, &watchY, &watchZ, &top, &bottom, &eyeHeading) == 17) {
            frame = overlay == CameraNormalSchoolUpper && room == 34 ? row : 0;
            continue;
        }
        CameraVector target, velocity;
        int dt;
        if (!frame || sscanf(line, "vcm %u %*d %*d %*d %*d %d %d %d %d %d %d %d",
                             &row, &target.x, &target.y, &target.z, &velocity.x,
                             &velocity.y, &velocity.z, &dt) != 8 || row != frame)
            continue;
        int previous = road;
        road = cameraSelectRoad(map, road, x, z, heading, false);
        bool update = !motion.active || road != previous || memcmp(&target, &lastTarget, sizeof target) ||
                      memcmp(&velocity, &lastVelocity, sizeof velocity);
        if (road != expected || road == CameraNoRoad ||
            (update && !cameraTickPointChase(&motion, &map->roads[road], x, z, top, 0, 0, dt, false))) {
            fprintf(stderr, "%s frame %u selected road %d, expected %d\n", path, frame, road, expected);
            ok = false;
            break;
        }
        if (road != previous && previous != CameraNoRoad) switches++;
        double angle = eyeHeading * (6.283185307179586 / 4096);
        CameraPose view = cameraPointWatch(motion.road, motion.eye, x, z, bottom,
                                          lround(sin(angle)*4096), lround(cos(angle)*4096));
        if (view.x != eyeX || view.z != eyeZ) {
            fprintf(stderr, "%s frame %u eye (%d,%d), expected (%d,%d)\n",
                    path, frame, view.x, view.z, eyeX, eyeZ);
            ok = false;
            break;
        }
        unsigned dy = abs(view.y-eyeY);
        if (dy > maxYError) maxYError = dy;
        unsigned errors[] = {abs(view.watchX-watchX), abs(view.watchY-watchY), abs(view.watchZ-watchZ)};
        for (unsigned i = 0; i < 3; i++) {
            if (errors[i] > maxWatchError) maxWatchError = errors[i];
            if (x == lastX && z == lastZ && errors[i] > maxSettledWatchError) maxSettledWatchError = errors[i];
        }
        lastX = x;
        lastZ = z;
        lastTarget = target;
        lastVelocity = velocity;
        count++;
    }
    if (ferror(file)) ok = false;
    if (fclose(file)) ok = false;
    printf("%s: %u samples, %u switches, max Y error %u, max watch error %u, settled watch error %u (Q12)\n",
           path, count, switches, maxYError, maxWatchError, maxSettledWatchError);
    return ok && count && switches == 1 && maxYError <= 32 &&
           maxWatchError <= 192 && maxSettledWatchError <= 64;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Usage: %s camera.dat lab-east.log lab-west.log\n", argv[0]);
        return 2;
    }
    FILE *file = fopen(argv[1], "rb");
    if (!file) {
        perror(argv[1]);
        return 2;
    }
    CameraRoads map;
    bool valid = cameraLoadRoads(file, CameraNormalSchoolUpper, &map);
    if (fclose(file) || !valid) return 2;
    bool east = compare(&map, argv[2]);
    bool west = compare(&map, argv[3]);
    return !east || !west;
}
