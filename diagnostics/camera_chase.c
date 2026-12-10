// Compare chase and fixed-angle camera roads with original USA 1.1 traces.
#include "camera.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned frame, overlay, room, rail;
    CameraVector watch;
    int road, dt, bottomY;
    CameraSubject actor;
    CameraMotion camera;
} Sample;

typedef enum { SeedFromTrace, WarpOnArrival, WarpOnStair, WarpOnSceneSkip, ResumeCourtyardScene, WarpFromScene, BoilerGateArrival, BlendFromScene } ChaseStart;

static unsigned axisError(CameraVector actual, CameraVector expected)
{
    unsigned worst = abs(actual.x-expected.x);
    unsigned y = abs(actual.y-expected.y), z = abs(actual.z-expected.z);
    if (y > worst) worst = y;
    return z > worst ? z : worst;
}

static bool incompleteSample(FILE *file, const Sample *row)
{
    fpos_t position;
    if (fgetpos(file, &position)) return false;

    char line[512];
    bool completed = false;
    while (fgets(line, sizeof line, file)) {
        if (!strncmp(line, "vc ", 3)) {
            unsigned overlay, room;
            int x, z, road;
            if (sscanf(line, "vc %*u %u %u %d %d %*d %*u %d", &overlay, &room, &x, &z, &road) != 5 ||
                overlay != row->overlay || room != row->room || road != row->road ||
                x != row->actor.position.x || z != row->actor.position.z)
                break;
        } else if (!strncmp(line, "vcm ", 4)) {
            CameraVector eye, target;
            if (sscanf(line, "vcm %*u %*d %d %d %d %d %d %d", &eye.x, &eye.y, &eye.z,
                       &target.x, &target.y, &target.z) != 6 || axisError(target, row->camera.target))
                break;
            if (axisError(eye, row->camera.eye)) {
                completed = true;
                break;
            }
        }
    }
    return !fsetpos(file, &position) && completed;
}

static unsigned watchErrorAt(const CameraRoad *road, const Sample *row)
{
    const CameraSubject *actor = &row->actor;
    double heading = actor->heading * (3.141592653589793 / 2048.0);
    CameraPose view = cameraRoadWatch(road, row->camera.eye, actor->position.x, actor->position.z,
                                     row->bottomY, lround(sin(heading)*4096), lround(cos(heading)*4096));
    cameraLimitRoadWatch(road, &view, 224);
    return axisError((CameraVector){view.watchX, view.watchY, view.watchZ}, row->watch);
}

static bool compare(const CameraRoads *map, const char *path, unsigned overlay, unsigned room,
                    ChaseStart start, bool roomProbe)
{
    const bool arena = overlay == 8 && room == 2;
    const bool lobby = overlay == 9 && room == 14;
    const bool yard = overlay == 10 && room == 31;
    const bool churchStreet = overlay == 10 && room == 6;
    const bool street = churchStreet || (overlay == 10 && (room == 2 || room == 27));
    const bool checkSwitches = room != 33 && room != 23;
    const bool basementStair = room == 3 && (overlay == 3 || overlay == 9);
    FILE *file = fopen(path, "r");
    if (!file) {
        perror(path);
        return false;
    }

    char line[512];
    Sample row = {0}, previous = {0};
    CameraMotion continuous = {0}, manual = {0};
    CameraVector manualWatch = {0};
    bool sceneProbe = start == WarpFromScene || start == BlendFromScene;
    bool gateProbe = start == BoilerGateArrival;
    static const CameraMoveParams gateMovement = {10240, 3072, 6144, 2048};
    static const CameraVector gateTarget = {249856, -4915, -245760};
    unsigned manualUpdates = 0, returns = 0;
    bool previousManual = false;
    unsigned samples = 0, switches = 0, targetError = 0, eyeError = 0, watchError = 0;
    unsigned arrivalError = 0;
    bool valid = true;
    while (fgets(line, sizeof line, file)) {
        CameraSubject *actor = &row.actor;
        CameraMotion *camera = &row.camera;
        if (!strncmp(line, "vc ", 3)) {
            valid = sscanf(line, "vc %u %u %u %d %d %*d %*d %d %*d %*d %*d %d %d %d %d %d %d",
                           &row.frame, &row.overlay, &row.room, &actor->position.x, &actor->position.z,
                           &row.road, &row.watch.x, &row.watch.y, &row.watch.z, &actor->topY, &row.bottomY, &actor->heading) == 12;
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
            unsigned frame, flags;
            valid = sscanf(line, "vcp %u %u %d %d %d %d %d", &frame, &flags, &actor->position.y, &actor->speed,
                           &actor->angularSpeed, &camera->idealHeading, &camera->exclusionRadius) == 7 &&
                    frame == row.frame;
            if (!valid) break;
            if (sceneProbe && (flags & 3)) {
                // VC_USER_CAM_F and VC_USER_WATCH_F keep the authored pose.
                manual = *camera;
                manualWatch = row.watch;
                manual.active = true;
                continue;
            }
            if (sceneProbe && !manual.active) continue;
            actor->nearEnemy = arena;
            bool search = arena && (flags & 512) && !(flags & 256);
            // A search update can expose the unclamped target before
            // vcAdjTgtMvVecYByCurNearRoad has run.
            if (search && (flags & 16)) continue;
            camera->road = &map->roads[row.road];
            camera->active = true;
            if (!previous.camera.active) {
                if (start != SeedFromTrace) {
                    int selected = cameraSelectRoad(map, CameraNoRoad, actor->position.x,
                                                    actor->position.z, actor->heading, false);
                    if (selected != row.road) {
                        fprintf(stderr, "frame %u: arrival selected road %d, expected %d\n", frame, selected, row.road);
                        valid = false;
                        break;
                    }
                    if (start == ResumeCourtyardScene) {
                        const CameraPose sceneEnd = {-73084, -19727, -221905, -80158, 0, -250716};
                        const CameraVector sceneTarget = {-72867, -20602, -221552};
                        cameraResumeFromScene(&continuous, camera->road, actor, sceneEnd, sceneTarget);
                    }
                    int dt = start == WarpOnSceneSkip || start == ResumeCourtyardScene ? 0 : row.dt;
                    if (start == BlendFromScene) {
                        CameraPose view = {manual.eye.x, manual.eye.y, manual.eye.z,
                                           manualWatch.x, manualWatch.y, manualWatch.z};
                        cameraResumeFromScene(&continuous, camera->road, actor, view, manual.eye);
                        continuous.idealHeading = manual.idealHeading;
                        continuous.exclusionRadius = manual.exclusionRadius;
                        valid = cameraTickRoad(&continuous, map, row.road, actor, dt, false);
                    } else if (sceneProbe)
                        valid = cameraWarpRoadFromScene(&continuous, map, row.road, actor,
                                                       manual.eye, manual.idealHeading, dt);
                    else valid = cameraTickRoad(&continuous, map, row.road, actor, dt, false);
                    if (!valid) break;
                    arrivalError = axisError(continuous.eye, camera->eye);
                } else continuous = *camera;
                previous = row;
                continue;
            }
            // A VBlank can interrupt after the target changes but before
            // vcExecCamera updates the eye and watch. Wait for the complete sample.
            if (row.road == previous.road && !axisError(camera->eye, previous.camera.eye)) {
                bool duplicate = !axisError(camera->velocity, previous.camera.velocity) &&
                                 !axisError(camera->target, previous.camera.target);
                if (duplicate && (lobby || yard) && axisError(row.watch, previous.watch)) {
                    unsigned error = watchErrorAt(continuous.road, &row);
                    if (error > watchError) watchError = error;
                    previous = row;
                    samples++;
                    continue;
                }
                if (duplicate || (!axisError(row.watch, previous.watch) && incompleteSample(file, &row)))
                    continue;
            }
            int last = continuous.road-map->roads;
            int selected = row.road;
            if (checkSwitches) selected = cameraSelectRoad(map, last, actor->position.x, actor->position.z, actor->heading, false);
            if (selected != row.road) {
                fprintf(stderr, "frame %u: selected %d, expected %d\n", row.frame, selected, row.road);
                valid = false;
                break;
            }
            switches += last != selected;
            bool manualEye = gateProbe && (flags & 1);
            if (manualEye) {
                if (axisError(gateTarget, camera->target)) {
                    valid = false;
                    break;
                }
                continuous.target = gateTarget;
                cameraAdvanceEyeWithParams(&continuous, row.dt, &gateMovement);
                manualUpdates++;
            } else if (!cameraTickRoad(&continuous, map, selected, actor, row.dt, search)) {
                valid = false;
                break;
            }
            returns += previousManual && !manualEye;
            previousManual = manualEye;
            unsigned target = axisError(continuous.target, camera->target);
            unsigned eye = axisError(continuous.eye, camera->eye);
            if (target > targetError) targetError = target;
            if (eye > eyeError) eyeError = eye;
            if (cameraRoadMode(continuous.road) == CameraFixedAngle ||
                (roomProbe && !search && axisError(row.watch, previous.watch))) {
                unsigned watch = watchErrorAt(continuous.road, &row);
                if (watch > watchError) watchError = watch;
            }
            previous = row;
            samples++;
        }
        if (!valid) break;
    }
    if (ferror(file)) valid = false;
    if (fclose(file)) valid = false;
    printf("%s: %u updates, maximum target error %u and eye error %u Q12 units\n",
           path, samples, targetError, eyeError);
    if (start != SeedFromTrace) {
        printf("Initial eye error %u, maximum watch error %u Q12 units\n", arrivalError, watchError);
        if (gateProbe) {
            printf("%u manual updates, %u returns to the automatic road, %u switches\n", manualUpdates, returns, switches);
            return valid && switches && returns == 2 && manualUpdates > 100 &&
                   arrivalError <= 12 && targetError <= 64 && eyeError <= 96 && watchError <= 48;
        }
        if (start == ResumeCourtyardScene)
            return valid && samples && arrivalError <= 16 && targetError <= 640 && eyeError <= 640;
        // The teacher-room routes include sustained running and turns.
        bool teacherTurn = overlay == 5 && (room == 6 || room == 7);
        bool lowerStairs = basementStair || (overlay == 3 && room == 12 && start == WarpOnStair);
        bool churchBell = overlay == 9 && room == 12 && sceneProbe;
        bool corridorTurn = overlay == 4 && room == 32;
        unsigned eyeLimit = teacherTurn || lowerStairs || corridorTurn || churchStreet ? 96 :
                            roomProbe ? 48 : overlay == 5 && room != 23 ? 64 : 32;
        unsigned targetLimit = corridorTurn ? 112 : basementStair ? 104 : teacherTurn || lowerStairs || street ? 96 : 64;
        unsigned arrivalLimit = churchBell || lobby ? 32 : sceneProbe ? 16 : roomProbe ? 12 : start == WarpOnStair ? 8 : 4;
        // A fixed road can stay at its first eye through the whole return.
        bool observed = samples || (sceneProbe && previous.camera.active);
        return valid && observed && arrivalError <= arrivalLimit && targetError <= targetLimit && eyeError <= eyeLimit &&
               (!roomProbe || watchError <= (street || yard ? 128u : 96u));
    }
    if (checkSwitches) {
        printf("%u switches, maximum watch error %u Q12 units\n", switches, watchError);
        if (basementStair)
            return valid && samples && targetError <= 96 && eyeError <= 96 && watchError <= 96;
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
        {"--arena-intro-full", 8, 2, BlendFromScene},
        {"--arena-intro-skip", 8, 2, WarpFromScene},
        {"--boiler-wake", 9, 2, BlendFromScene},
        {"--boiler-gate", 5, 2, BoilerGateArrival},
        {"--equipment", CameraNormalSchoolUpper, 35, SeedFromTrace},
        {"--equipment-entry", CameraNormalSchoolUpper, 35, WarpOnArrival},
        {"--music", CameraNormalSchoolUpper, 39, SeedFromTrace},
        {"--courtyard-intro-end", 5, 23, ResumeCourtyardScene},
        {"--courtyard-intro-skip", 5, 23, WarpOnSceneSkip},
        {"--school-basement-return", 3, 12, WarpOnStair},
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
    unsigned overlay = routes[route].overlay, room = routes[route].room;
    ChaseStart start = routes[route].start;
    bool followProbe = argc > 1 && !strcmp(argv[1], "--follow");
    bool sceneProbe = argc > 1 && !strcmp(argv[1], "--scene-warp");
    bool roomProbe = followProbe || sceneProbe || (argc > 1 && !strcmp(argv[1], "--arrival"));
    if (roomProbe) {
        char trailing;
        if (argc < 6 || sscanf(argv[2], "%u%c", &overlay, &trailing) != 1 || overlay > 255 ||
            sscanf(argv[3], "%u%c", &room, &trailing) != 1 || room > 255) {
            fprintf(stderr, "Usage: %s [--arrival|--follow|--scene-warp] map room camera.dat trace.log [trace.log ...]\n", argv[0]);
            return 2;
        }
        start = followProbe ? SeedFromTrace : sceneProbe ? WarpFromScene : WarpOnArrival;
        first = 4;
    }
    if (start == BlendFromScene || (overlay == 8 && room == 2)) roomProbe = true;
    if (argc < first+2) {
        fprintf(stderr, "Usage: %s [--arena-intro-full|--arena-intro-skip|--boiler-wake|--boiler-gate|--equipment|--equipment-entry|--music|--courtyard-intro-end|--courtyard-intro-skip|--school-basement-return|"
                        "--otherworld-side-hall|--otherworld-storage|--otherworld-east-door|--otherworld-west-stair|"
                        "--otherworld-east-stair|--otherworld-upper-east-stair|--otherworld-upper-west-stair] "
                        "camera.dat trace.log [trace.log ...]\n"
                        "       %s [--arrival|--follow|--scene-warp] map room camera.dat trace.log [trace.log ...]\n", argv[0], argv[0]);
        return 2;
    }
    FILE *file = fopen(argv[first], "rb");
    if (!file) {
        perror(argv[first]);
        return 2;
    }
    CameraRoads map;
    bool valid = cameraLoadRoads(file, overlay, &map);
    if (fclose(file) || !valid) return 2;
    for (int i = first+1; i < argc; i++)
        if (!compare(&map, argv[i], overlay, room, start, roomProbe))
            valid = false;
    return !valid;
}
