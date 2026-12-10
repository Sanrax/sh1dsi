// SPDX-License-Identifier: GPL-3.0-only
// Compare the port's road selector and constrained chase target against USA 1.1.
#include "camera.h"
#include <math.h>
#include <stdlib.h>

enum { MapCount = 12 };

typedef struct {
    unsigned frame, map, room, enemy;
    int x, z, heading, expected;
    CameraPose view;
    int topY, bottomY, eyeHeading;
} TraceRow;

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "Usage: %s camera.dat walk.log [reference.log ...]\n", argv[0]);
        return 2;
    }
    CameraRoads maps[MapCount] = {0};
    FILE *file = fopen(argv[1], "rb");
    if (!file) { perror(argv[1]); return 2; }
    for (unsigned map = 3; map < MapCount; map++) {
        if (map == 7) continue;
        rewind(file);
        if (!cameraLoadRoads(file, map, &maps[map])) break;
    }
    if (!maps[MapCount-1].count || fclose(file)) {
        fprintf(stderr, "Invalid camera bundle: %s\n", argv[1]);
        return 2;
    }
    unsigned sampled = 0, mismatches = 0, switches = 0;
    unsigned pointSamples = 0, eyeMismatches = 0, maxWatchError = 0;
    for (int arg = 2; arg < argc; arg++) {
        file = fopen(argv[arg], "r");
        if (!file) { perror(argv[arg]); return 2; }
        char line[512];
        TraceRow last = {0};
        while (fgets(line, sizeof line, file)) {
            TraceRow row;
            if (sscanf(line, "vc %u %u %u %d %d %d %u %d %d %d %d %d %d %d %d %d %d",
                       &row.frame, &row.map, &row.room, &row.x, &row.z, &row.heading,
                       &row.enemy, &row.expected, &row.view.x, &row.view.y, &row.view.z,
                       &row.view.watchX, &row.view.watchY, &row.view.watchZ, &row.topY,
                       &row.bottomY, &row.eyeHeading) != 17)
                continue;
            if (row.map < MapCount && maps[row.map].count && last.map == row.map &&
                last.room == row.room && last.frame+1 == row.frame) {
                int actual = cameraSelectRoad(&maps[row.map], last.expected, row.x, row.z, row.heading, row.enemy);
                if (row.expected != last.expected) switches++;
                if (actual != row.expected && mismatches++ < 12)
                    fprintf(stderr, "%s VBlank %u map %u room %u pose (%d,%d,%d) road %d -> %d, expected %d\n",
                            argv[arg], row.frame, row.map, row.room, row.x, row.z, row.heading,
                            last.expected, actual, row.expected);
                sampled++;
                // The first trace is the stationary-road walk scenario.
                if (arg == 2 && row.map == CameraNormalSchoolUpper && row.room == 39 &&
                    actual == 37 && actual == last.expected) {
                    const CameraRoad *road = &maps[row.map].roads[actual];
                    double angle = row.eyeHeading * (6.283185307179586 / 4096);
                    CameraSubject actor = {{row.x, row.bottomY, row.z}, row.topY, row.eyeHeading, 0, 0, row.enemy};
                    CameraMotion motion = {0};
                    if (cameraTickRoad(&motion, &maps[row.map], actual, &actor, 0, false)) {
                        CameraPose view = cameraRoadWatch(road, motion.eye, row.x, row.z, row.bottomY,
                                                         lround(sin(angle)*4096), lround(cos(angle)*4096));
                        cameraLimitRoadWatch(road, &view, 224);
                        pointSamples++;
                        if (view.x != row.view.x || view.y != row.view.y || view.z != row.view.z)
                            eyeMismatches++;
                        int errors[] = {abs(view.watchX-row.view.watchX), abs(view.watchY-row.view.watchY),
                                        abs(view.watchZ-row.view.watchZ)};
                        for (unsigned i = 0; i < sizeof errors/sizeof errors[0]; i++)
                            if ((unsigned)errors[i] > maxWatchError) maxWatchError = errors[i];
                    }
                }
            }
            last = row;
        }
        if (ferror(file) || fclose(file)) return 2;
    }
    printf("%u rows and %u road switches checked, %u mismatches\n", sampled, switches, mismatches);
    printf("%u matching-road chase samples, %u eye mismatches, maximum watch error %u Q12 units\n",
           pointSamples, eyeMismatches, maxWatchError);
    return mismatches || !sampled || eyeMismatches || maxWatchError > 64 || !pointSamples;
}
