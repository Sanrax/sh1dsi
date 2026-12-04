// Compare the enemy-adjusted watch target while holding View in USA 1.1.
#include "camera.h"
#include <assert.h>
#include <stdlib.h>
#include <math.h>

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s camera.dat split-head-search.log\n", argv[0]);
        return 2;
    }

    CameraRoads map;
    FILE *file = fopen(argv[1], "rb");
    if (!file) return 2;
    bool valid = cameraLoadRoads(file, 8, &map);
    if (fclose(file) || !valid) return 2;
    file = fopen(argv[2], "r");
    if (!file) return 2;

    int road = CameraNoRoad;
    unsigned count = 0, maxError = 0, turns = 0;
    char line[512];
    while (fgets(line, sizeof line, file)) {
        unsigned frame, flags;
        int heading, distance;
        CameraVector actor, enemy, expected, watch;
        if (sscanf(line, "search %u %u %d %d %d %d %d %d %d %d %d %d %d",
                   &frame, &flags, &actor.x, &actor.y, &actor.z, &heading, &distance,
                   &expected.x, &expected.y, &expected.z, &enemy.x, &enemy.y, &enemy.z) != 13 ||
            !(flags & 512) || (flags & (256 | 16)))
            continue;
        double angle = heading * (3.141592653589793 / 2048.0);
        int sine = lround(sin(angle)*4096), cosine = lround(cos(angle)*4096);
        road = cameraSelectRoad(&map, road, actor.x, actor.z, heading, true);
        CameraFocus focus = {.distance = distance, .watchY = enemy.y-2864};
        if (road != 70 || !cameraFarWatch(&map.roads[road], actor, &focus, sine, cosine, &watch)) {
            fprintf(stderr, "Invalid road or search target at sample %u\n", frame);
            return 1;
        }
        unsigned errors[] = {abs(watch.x-expected.x), abs(watch.y-expected.y), abs(watch.z-expected.z)};
        for (unsigned i = 0; i < 3; i++)
            if (errors[i] > maxError) maxError = errors[i];
        count++;
        if (heading) turns++;
    }
    if (ferror(file) || fclose(file)) return 2;

    CameraFocus close;
    CameraVector target;
    assert(cameraFocusEnemy((CameraVector){0}, (CameraVector){0,0,1000}, 0, &close));
    assert(close.distance == 1000);
    assert(cameraFarWatch(&map.roads[70], (CameraVector){0}, &close, 0, 4096, &target));
    assert(target.z == 1638 && target.y == -1548);
    assert(!cameraFocusEnemy((CameraVector){0}, (CameraVector){0,0,15*4096}, 0, &close));

    printf("%u Split Head samples, maximum watch error %u Q12 units\n", count, maxError);
    return turns ? (turns < 32 || maxError > 12) : (count < 48 || maxError != 0);
}
