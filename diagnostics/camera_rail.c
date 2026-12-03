// Compare doorway camera and chase handoff with the USA 1.1 camera trace.
#include "camera.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned frame, overlay, room, rail;
    int road, dt, pitch, yaw;
    CameraSubject actor;
    CameraMotion motion;
    CameraVector watch;
} Sample;

static unsigned error(CameraVector a, CameraVector b)
{
    unsigned x = abs(a.x-b.x), y = abs(a.y-b.y), z = abs(a.z-b.z);
    if (y > x) x = y;
    return z > x ? z : x;
}

static bool compare(const CameraRoads *roads, FILE *file, unsigned overlay, unsigned room)
{
    char line[512];
    Sample row = {0}, previous = {0};
    CameraDoorRail rail = {0};
    CameraMotion motion = {0};
    unsigned railFrames = 0, handoff = 0, visits = 0, handoffError = 0, targetError = 0, eyeError = 0, watchError = 0, aimError = 0;
    while (fgets(line, sizeof line, file)) {
        CameraSubject *actor = &row.actor;
        CameraMotion *expected = &row.motion;
        if (!strncmp(line, "vc ", 3)) {
            if (sscanf(line, "vc %u %u %u %d %d %*d %*d %d %*d %*d %*d %d %d %d %d %*d %d",
                       &row.frame, &row.overlay, &row.room, &actor->position.x, &actor->position.z,
                       &row.road, &row.watch.x, &row.watch.y, &row.watch.z, &actor->topY, &actor->heading) != 11)
                return false;
        } else if (row.frame && !strncmp(line, "vcm ", 4)) {
            unsigned frame;
            if (sscanf(line, "vcm %u %*d %d %d %d %d %d %d %d %d %d %d %u", &frame,
                       &expected->eye.x, &expected->eye.y, &expected->eye.z, &expected->target.x, &expected->target.y,
                       &expected->target.z, &expected->velocity.x, &expected->velocity.y, &expected->velocity.z,
                       &row.dt, &row.rail) != 12) return false;
            if (row.frame != frame) row.frame = 0;
        } else if (row.frame && !strncmp(line, "vcp ", 4)) {
            unsigned frame;
            if (sscanf(line, "vcp %u %*d %d %d %d %*d %*d %d %d", &frame, &actor->position.y, &actor->speed,
                       &actor->angularSpeed, &row.pitch, &row.yaw) != 6 || frame != row.frame) return false;
            if (row.overlay != overlay || row.room != room || (unsigned)row.road >= roads->count) {
                rail = (CameraDoorRail){0};
                motion = (CameraMotion){0};
                previous = (Sample){0};
                continue;
            }
            if (!motion.active) {
                if (!row.rail) continue;
                cameraStartDoorRail(&rail, actor->position, actor->heading);
                visits++;
            } else if (!error(expected->eye, previous.motion.eye)) {
                // VBlank can see a new heading, rail flag, target or velocity
                // before the eye moves. On the rail a complete update can
                // also change the view angles while the eye is stationary.
                bool watchMoved = error(row.watch, previous.watch);
                bool anglesChanged = row.pitch != previous.pitch || row.yaw != previous.yaw;
                bool railViewChanged = previous.rail && row.rail && (watchMoved || anglesChanged);
                // A rounded-zero eye step can still update the chase target and exclusion radius.
                bool stationaryChase = !previous.rail && !row.rail && watchMoved &&
                    ((expected->velocity.x*row.dt) >> 12) == 0 &&
                    ((expected->velocity.y*row.dt) >> 12) == 0 &&
                    ((expected->velocity.z*row.dt) >> 12) == 0;
                if (!railViewChanged && !stationaryChase) continue;
            }

            CameraPose watch;
            const CameraRoad *road = &roads->roads[row.road];
            bool onRail = cameraTickDoorRail(&rail, &motion, road, actor, NULL, row.dt, false, &watch);
            if (onRail != !!row.rail) {
                fprintf(stderr, "rail mismatch at %u, pose (%d,%d), heading %d\n", frame, actor->position.x, actor->position.z, actor->heading);
                return false;
            }
            if (!onRail) {
                if (!cameraTickRoad(&motion, roads, row.road, actor, row.dt, false)) return false;
                handoff++;
            } else {
                unsigned diff = error((CameraVector){watch.watchX, watch.watchY, watch.watchZ}, row.watch);
                if (diff > watchError) watchError = diff;
                cameraTrackAim(&motion.aim, watch, actor, false, row.dt);
                unsigned p = abs(motion.aim.pitch-row.pitch), y = abs(motion.aim.yaw-row.yaw);
                if (y > 2048) y = 4096-y;
                if (p > aimError) aimError = p;
                if (y > aimError) aimError = y;
                railFrames++;
            }
            unsigned target = error(expected->target, motion.target), eye = error(expected->eye, motion.eye);
            if (onRail) {
                if (target > targetError) targetError = target;
                if (eye > eyeError) eyeError = eye;
            } else if (eye > handoffError) handoffError = eye;
            previous = row;
        }
    }
    printf("%u entries, %u rail updates, %u chase updates, maximum Q12 errors:\n"
           "rail target %u, rail eye %u, rail watch %u, rail aim %u, chase eye %u\n",
           visits, railFrames, handoff, targetError, eyeError, watchError, aimError, handoffError);
    bool south = room == 13;
    bool needsHandoff = south || room == 16 || room == 23 || room == 31;
    // The rail position is independent of the original head-pose watch effect.
    unsigned watchLimit = south ? 960 : 512, aimLimit = south ? 52 : 16;
    return !ferror(file) && visits && railFrames > 15 && (!needsHandoff || handoff) && targetError <= 16 && eyeError <= 16 &&
           watchError <= watchLimit && aimError <= aimLimit && handoffError <= 96;
}

int main(int argc, char **argv)
{
    bool east = argc > 1 && !strcmp(argv[1], "--east");
    bool north = argc > 1 && !strcmp(argv[1], "--north");
    bool south = argc > 1 && !strcmp(argv[1], "--south");
    bool courtyard = argc > 1 && !strcmp(argv[1], "--courtyard");
    unsigned overlay = north || south || courtyard ? 3 : CameraNormalSchoolUpper;
    unsigned room = courtyard ? 23 : north ? 16 : south ? 13 : east ? 31 : 33;
    int first = east || north || south || courtyard ? 2 : 1;
    if (argc < first + 2) {
        fprintf(stderr, "Usage: %s [--east|--north|--south|--courtyard] camera.dat trace.log [trace.log ...]\n", argv[0]);
        return 2;
    }
    FILE *data = fopen(argv[first], "rb");
    if (!data) return 2;
    CameraRoads roads;
    bool valid = cameraLoadRoads(data, overlay, &roads);
    fclose(data);
    if (!valid) return 2;
    for (int i = first + 1; i < argc; i++) {
        FILE *trace = fopen(argv[i], "r");
        if (!trace) return 2;
        printf("%s\n", argv[i]);
        if (!compare(&roads, trace, overlay, room)) valid = false;
        fclose(trace);
    }
    return !valid;
}
