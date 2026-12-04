// Compare chase and fixed-angle camera roads with original USA 1.1 traces.
#include "camera.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned frame, overlay, room, rail;
    CameraVector watch;
    int road, dt;
    CameraSubject actor;
    CameraMotion camera;
} Sample;

typedef enum { SeedFromTrace, WarpOnArrival, WarpOnStair, ResumeCourtyardScene } ChaseStart;

static unsigned axisError(CameraVector actual, CameraVector expected)
{
    unsigned worst = abs(actual.x-expected.x);
    unsigned y = abs(actual.y-expected.y), z = abs(actual.z-expected.z);
    if (y > worst) worst = y;
    return z > worst ? z : worst;
}

static bool compare(const CameraRoads *map, const char *path, unsigned overlay, unsigned room, ChaseStart start)
{
    const bool checkSwitches = room != 33 && room != 23;
    FILE *file = fopen(path, "r");
    if (!file) {
        perror(path);
        return false;
    }

    char line[512];
    Sample row = {0};
    CameraMotion previous = {0}, continuous = {0};
    unsigned samples = 0, switches = 0, targetError = 0, eyeError = 0, watchError = 0;
    unsigned arrivalError = 0;
    bool valid = true;
    while (fgets(line, sizeof line, file)) {
        CameraSubject *actor = &row.actor;
        CameraMotion *camera = &row.camera;
        if (!strncmp(line, "vc ", 3)) {
            valid = sscanf(line, "vc %u %u %u %d %d %*d %*d %d %*d %*d %*d %d %d %d %d %*d %d",
                           &row.frame, &row.overlay, &row.room, &actor->position.x, &actor->position.z,
                           &row.road, &row.watch.x, &row.watch.y, &row.watch.z, &actor->topY, &actor->heading) == 11;
        } else if (row.frame && !strncmp(line, "vcm ", 4)) {
            unsigned frame;
            valid = sscanf(line, "vcm %u %*d %d %d %d %d %d %d %d %d %d %d %u", &frame,
                           &camera->eye.x, &camera->eye.y, &camera->eye.z, &camera->target.x, &camera->target.y,
                           &camera->target.z, &camera->velocity.x, &camera->velocity.y, &camera->velocity.z,
                           &row.dt, &row.rail) == 12;
            // The frontend can log the camera without a valid player pose during a load.
            if (valid && frame != row.frame) row.frame = 0;
        } else if (row.frame && !strncmp(line, "vcp ", 4) && row.overlay == overlay && row.room == room &&
                   (unsigned)row.road < map->count && !row.rail) {
            unsigned frame;
            valid = sscanf(line, "vcp %u %*d %d %d %d %d %d", &frame, &actor->position.y, &actor->speed,
                           &actor->angularSpeed, &camera->idealHeading, &camera->exclusionRadius) == 6 &&
                    frame == row.frame;
            if (!valid) break;
            camera->road = &map->roads[row.road];
            camera->active = true;
            if (!previous.active) {
                if (start != SeedFromTrace) {
                    if (start == ResumeCourtyardScene) {
                        const CameraPose sceneEnd = {-73084, -19727, -221905, -80158, 0, -250716};
                        const CameraVector sceneTarget = {-72867, -20602, -221552};
                        cameraResumeFromScene(&continuous, camera->road, actor, sceneEnd, sceneTarget);
                    }
                    int dt = room == 23 ? 0 : row.dt;
                    valid = cameraTickRoad(&continuous, map, row.road, actor, dt, false);
                    if (!valid) break;
                    arrivalError = axisError(continuous.eye, camera->eye);
                } else continuous = *camera;
                previous = *camera;
                continue;
            }
            // VBlanks can include the new player pose before the camera update.
            if (!memcmp(camera, &previous, sizeof *camera)) continue;
            int last = continuous.road-map->roads;
            int selected = row.road;
            if (checkSwitches) selected = cameraSelectRoad(map, last, actor->position.x, actor->position.z, actor->heading, false);
            if (selected != row.road) {
                fprintf(stderr, "frame %u: selected %d, expected %d\n", row.frame, selected, row.road);
                valid = false;
                break;
            }
            switches += last != selected;
            if (!cameraTickRoad(&continuous, map, selected, actor, row.dt, false)) {
                valid = false;
                break;
            }
            unsigned target = axisError(continuous.target, camera->target);
            unsigned eye = axisError(continuous.eye, camera->eye);
            if (target > targetError) targetError = target;
            if (eye > eyeError) eyeError = eye;
            if (cameraRoadMode(continuous.road) == CameraFixedAngle) {
                CameraPose look = cameraRoadWatch(continuous.road, camera->eye, 0, 0, 0, 0, 0);
                unsigned watch = axisError((CameraVector){look.watchX, look.watchY, look.watchZ}, row.watch);
                if (watch > watchError) watchError = watch;
            }
            previous = *camera;
            samples++;
        }
        if (!valid) break;
    }
    if (ferror(file)) valid = false;
    if (fclose(file)) valid = false;
    printf("%s: %u updates, maximum target error %u and eye error %u Q12 units\n",
           path, samples, targetError, eyeError);
    if (start != SeedFromTrace) {
        printf("Initial eye error %u Q12 units\n", arrivalError);
        if (start == ResumeCourtyardScene)
            return valid && samples && arrivalError <= 16 && targetError <= 640 && eyeError <= 640;
        unsigned eyeLimit = overlay == 5 && room != 23 ? 64 : 32;
        unsigned arrivalLimit = start == WarpOnStair ? 8 : 4;
        return valid && samples && arrivalError <= arrivalLimit && targetError <= 64 && eyeError <= eyeLimit;
    }
    if (checkSwitches) {
        printf("%u switches, maximum fixed watch error %u Q12 units\n", switches, watchError);
        return valid && samples && switches && targetError <= 16 && eyeError <= 64 && watchError <= 48;
    }
    return valid && samples && targetError <= 64 && eyeError <= 32;
}

int main(int argc, char **argv)
{
    static const struct {
        const char *option;
        unsigned overlay, room;
        ChaseStart start;
    } routes[] = {
        {"--equipment", CameraNormalSchoolUpper, 35, SeedFromTrace},
        {"--equipment-entry", CameraNormalSchoolUpper, 35, WarpOnArrival},
        {"--music", CameraNormalSchoolUpper, 39, SeedFromTrace},
        {"--courtyard-intro-end", 5, 23, ResumeCourtyardScene},
        {"--courtyard-intro-skip", 5, 23, WarpOnArrival},
        {"--otherworld-side-hall", 5, 17, WarpOnArrival},
        {"--otherworld-storage", 5, 10, WarpOnArrival},
        {"--otherworld-east-door", 5, 12, WarpOnArrival},
        {"--otherworld-west-stair", 5, 11, WarpOnStair},
        {"--otherworld-east-stair", 5, 12, WarpOnStair},
        {"--otherworld-upper-east-stair", 6, 31, WarpOnStair},
        {"--otherworld-upper-west-stair", 6, 30, WarpOnStair},
        {"", CameraNormalSchoolUpper, 33, SeedFromTrace},
    };
    unsigned route = sizeof routes/sizeof routes[0]-1;
    int first = 1;
    for (unsigned i = 0; argc > 1 && i < route; i++) {
        if (strcmp(argv[1], routes[i].option)) continue;
        route = i;
        first++;
    }
    if (argc < first+2) {
        fprintf(stderr, "Usage: %s [--equipment|--equipment-entry|--music|--courtyard-intro-end|--courtyard-intro-skip|"
                        "--otherworld-side-hall|--otherworld-storage|--otherworld-east-door|--otherworld-west-stair|"
                        "--otherworld-east-stair|--otherworld-upper-east-stair|--otherworld-upper-west-stair] "
                        "camera.dat trace.log [trace.log ...]\n", argv[0]);
        return 2;
    }
    FILE *file = fopen(argv[first], "rb");
    if (!file) {
        perror(argv[first]);
        return 2;
    }
    CameraRoads map;
    bool valid = cameraLoadRoads(file, routes[route].overlay, &map);
    if (fclose(file) || !valid) return 2;
    for (int i = first+1; i < argc; i++)
        if (!compare(&map, argv[i], routes[route].overlay, routes[route].room, routes[route].start))
            valid = false;
    return !valid;
}
