// Compare individual camera acceleration steps against vcWork in USA 1.1.
#include "camera.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    CameraMotion motion;
    unsigned frame, rail;
    int road, dt;
} MotionRow;

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s stairs-trace.log\n", argv[0]);
        return 2;
    }
    FILE *file = fopen(argv[1], "r");
    if (!file) { perror(argv[1]); return 2; }

    unsigned updates = 0, maxError = 0;
    char line[512];
    MotionRow previous = {0};
    while (fgets(line, sizeof line, file)) {
        MotionRow row = {0};
        CameraMotion *curr = &row.motion;
        if (sscanf(line, "vcm %u %d %d %d %d %d %d %d %d %d %d %d %u",
                   &row.frame, &row.road, &curr->eye.x, &curr->eye.y, &curr->eye.z,
                   &curr->target.x, &curr->target.y, &curr->target.z,
                   &curr->velocity.x, &curr->velocity.y, &curr->velocity.z,
                   &row.dt, &row.rail) != 13)
            continue;

        if ((row.road == 37 || row.road == 38) && (previous.road == 37 || previous.road == 38) &&
            row.frame == previous.frame+1 && !row.rail && !previous.rail &&
            memcmp(&curr->eye, &previous.motion.eye, sizeof curr->eye) != 0) {
            CameraMotion test = previous.motion;
            test.target = curr->target;
            cameraAdvanceEye(&test, row.dt);
            const int errors[] = {abs(test.eye.x-curr->eye.x), abs(test.eye.y-curr->eye.y),
                                  abs(test.eye.z-curr->eye.z)};
            for (unsigned i = 0; i < 3; i++)
                if ((unsigned)errors[i] > maxError) {
                    maxError = errors[i];
                    if (maxError > 50)
                        fprintf(stderr, "frame %u road %d dt %d eye error %u\n", row.frame, row.road, row.dt, maxError);
                }
            updates++;
        }
        previous = row;
    }
    if (ferror(file) || fclose(file)) return 2;
    printf("Compared %u camera updates with a maximum per-axis error of %u Q12 units.\n", updates, maxError);
    return !updates || maxError > 32;
}
