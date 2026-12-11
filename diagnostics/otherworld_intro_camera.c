// Compare the authored MAP1_S02 targets and their handoff to road 54.
#include <stdio.h>
#include <stdlib.h>
#include "otherworld_camera.h"

static int eyeError(CameraVector actual, CameraVector expected)
{
    int x = abs(actual.x-expected.x);
    int y = abs(actual.y-expected.y);
    int z = abs(actual.z-expected.z);
    int largest = x > y ? x : y;
    return largest > z ? largest : z;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s camera.dat trace.log\n", argv[0]);
        return 2;
    }
    FILE *data = fopen(argv[1], "rb");
    FILE *trace = fopen(argv[2], "r");
    if (!data || !trace) return 2;
    CameraRoads roads;
    if (!cameraLoadRoads(data, 5, &roads) || fclose(data)) return 2;

    OtherworldCamera camera;
    otherworldCameraStart(&camera);
    CameraVector previous = camera.motion.eye;
    CameraSubject subject = {0};
    unsigned map = 0, room = 0, flags;
    int road, dt;
    int manualUpdates = 0, differingTargets = 0, maxManual = 0, finalManual = 0;
    int chaseUpdates = 0, firstChase = 0, maxChase = 0;
    CameraVector expected, target;
    char line[512];
    while (fgets(line, sizeof line, trace)) {
        if (sscanf(line, "vc %*u %u %u %d %d %*d %*u %*d %*d %*d %*d %*d %*d %*d %d %*d %d",
                   &map, &room, &subject.position.x, &subject.position.z, &subject.topY, &subject.heading) == 6)
            continue;
        if (map != 5 || room != 23 ||
            sscanf(line, "vcm %*u %d %d %d %d %d %d %d %*d %*d %*d %d", &road,
                   &expected.x, &expected.y, &expected.z, &target.x, &target.y, &target.z, &dt) != 8)
            continue;
        if (!fgets(line, sizeof line, trace) ||
            sscanf(line, "vcp %*u %u %d %d %d", &flags, &subject.position.y, &subject.speed,
                   &subject.angularSpeed) != 4)
            return 2;
        // Multiple VBlank samples can describe one completed camera update.
        if (!eyeError(expected, previous)) continue;
        if (flags & 3) {
            if (target.x != -86835 && target.x != -72867) continue;
            previous = expected;
            otherworldCameraAdvance(&camera, dt);
            manualUpdates++;
            differingTargets += eyeError(target, camera.motion.target) != 0;
            finalManual = eyeError(expected, camera.motion.eye);
            if (finalManual > maxManual) maxManual = finalManual;
        } else if (manualUpdates && road == 54) {
            previous = expected;
            if (!chaseUpdates) {
                camera.motion.road = &roads.roads[road];
                camera.motion.idealHeading = subject.heading+2048;
                camera.motion.exclusionRadius = -1;
            }
            if (!cameraTickRoad(&camera.motion, &roads, road, &subject, dt, false)) return 2;
            int error = eyeError(expected, camera.motion.eye);
            if (!chaseUpdates++) firstChase = error;
            if (error > maxChase) maxChase = error;
        }
    }
    if (ferror(trace) || fclose(trace)) return 2;

    printf("Manual camera: %d updates, %d target differences, peak and final eye errors %d and %d Q12 units.\n",
           manualUpdates, differingTargets, maxManual, finalManual);
    printf("Chase camera: %d updates, first and peak eye errors %d and %d Q12 units.\n",
           chaseUpdates, firstChase, maxChase);
    return !(manualUpdates >= 250 && differingTargets <= 1 && maxManual <= 200 && finalManual <= 12 &&
             chaseUpdates >= 125 && firstChase <= 12 && maxChase <= 160);
}
