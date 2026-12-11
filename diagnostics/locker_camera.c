// Verify the MAP1_S03 locker camera against USA 1.1 reference traces.
#include "game_state.h"
#include "locker_camera.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned frame, overlay, room, flags;
    int index, dt, moveHeading;
    CameraSubject subject;
    CameraVector eye, target, watch, velocity;
    int idealHeading, exclusionRadius, pitch, yaw;
} Sample;

static int difference(CameraVector a, CameraVector b)
{
    int dx = abs(a.x - b.x), dy = abs(a.y - b.y), dz = abs(a.z - b.z);
    if (dy > dx) dx = dy;
    return dz > dx ? dz : dx;
}

static bool readSample(FILE *trace, Sample *sample)
{
    char line[512];
    while (fgets(line, sizeof line, trace)) {
        if (strncmp(line, "vc ", 3)) continue;
        CameraSubject *actor = &sample->subject;
        if (sscanf(line, "vc %u %u %u %d %d %d %*d %d %d %d %d %d %d %d %d %*d %d",
                   &sample->frame, &sample->overlay, &sample->room, &actor->position.x, &actor->position.z,
                   &sample->moveHeading, &sample->index, &sample->eye.x, &sample->eye.y, &sample->eye.z,
                   &sample->watch.x, &sample->watch.y, &sample->watch.z, &actor->topY, &actor->heading) != 15)
            continue;
        unsigned frame;
        if (!fgets(line, sizeof line, trace) ||
            sscanf(line, "vcm %u %*d %*d %*d %*d %d %d %d %d %d %d %d",
                   &frame, &sample->target.x, &sample->target.y, &sample->target.z,
                   &sample->velocity.x, &sample->velocity.y, &sample->velocity.z, &sample->dt) != 8 ||
            frame != sample->frame) continue;
        if (!fgets(line, sizeof line, trace) ||
            sscanf(line, "vcp %u %u %d %d %d %d %d %d %d", &frame, &sample->flags, &actor->position.y,
                   &actor->speed, &actor->angularSpeed, &sample->idealHeading, &sample->exclusionRadius,
                   &sample->pitch, &sample->yaw) != 9 || frame != sample->frame) continue;
        if (sample->overlay == 6 && sample->room == 38 && sample->index >= 0) return true;
    }
    return false;
}

static bool sameMotion(const Sample *a, const Sample *b)
{
    return a->flags == b->flags && a->index == b->index &&
           !difference(a->eye, b->eye) && !difference(a->target, b->target) &&
           !difference(a->watch, b->watch) && !difference(a->velocity, b->velocity) &&
           a->pitch == b->pitch && a->yaw == b->yaw;
}

static int angleDifference(int a, int b)
{
    return abs(((a - b + 2048) & 4095) - 2048);
}

static bool compare(FILE *data, FILE *trace, unsigned story)
{
    CameraRoads roads;
    if (!cameraLoadRoads(data, 6, &roads)) return false;
    CameraMotion motion = {0};
    LockerCameraState room = LockerCameraIdle;
    Sample previous = {0}, next = {0};
    unsigned samples = 0, manual = 0, fixed = 0, releases = 0;
    int largestEye = 0, largestTarget = 0, largestWatch = 0, largestAngle = 0;
    int index = CameraNoRoad;
    bool haveNext = readSample(trace, &next);
    // The post-key trace starts with the north aisle camera already tracking.
    if (haveNext && (story & LockerBodyFell) && (next.flags & 3)) room = LockerCameraFollowing;
    while (haveNext) {
        Sample row = next;
        haveNext = readSample(trace, &next);
        // The VBlank capture can interrupt the camera between target and eye updates.
        if (haveNext && row.index == next.index && row.flags == next.flags &&
            !difference(row.subject.position, next.subject.position) &&
            !difference(row.target, next.target) && !difference(row.eye, previous.eye) &&
            difference(row.eye, next.eye) && !difference(row.watch, previous.watch))
            continue;
        if (samples && sameMotion(&row, &previous)) continue;

        const CameraSubject *actor = &row.subject;
        int heading = actor->speed ? row.moveHeading : actor->heading;
        index = cameraSelectRoad(&roads, index, actor->position.x, actor->position.z, heading, false);
        if (index != row.index) {
            fprintf(stderr, "frame %u road %d expected %d\n", row.frame, index, row.index);
            return false;
        }
        const CameraOverride shot = lockerCameraOverride(&room, actor->position.x, actor->position.z, story);
        if (shot.active != !!(row.flags & 3)) {
            fprintf(stderr, "frame %u manual %u expected flags %u at %d %d\n", row.frame, shot.active, row.flags,
                    actor->position.x,actor->position.z);
            return false;
        }
        if (!samples) {
            if (shot.active && shot.warpEye &&
                difference(row.eye, (CameraVector){shot.target.x, shot.target.y, shot.target.z}))
                return false;
            motion = (CameraMotion){.eye = row.eye, .target = row.target, .velocity = row.velocity,
                .idealHeading = row.idealHeading, .exclusionRadius = row.exclusionRadius, .road = &roads.roads[index],
                .active = true, .aim = {.pitch = row.pitch, .yaw = row.yaw, .active = true}};
        } else if (shot.active) {
            motion.road = &roads.roads[index];
            cameraTickScenePose(&motion, actor, &shot, 0, row.dt);
        } else {
            if (shot.warpEye) {
                if (!cameraWarpRoadFromScene(&motion, &roads, index, actor, motion.eye, motion.idealHeading, row.dt))
                    return false;
                releases++;
            } else if (!cameraTickRoad(&motion, &roads, index, actor, row.dt, false)) return false;
            double angle = actor->heading * (3.141592653589793 / 2048.0);
            CameraPose view = cameraRoadWatch(motion.road, motion.eye, actor->position.x, actor->position.z,
                                               actor->position.y, lround(sin(angle) * 4096), lround(cos(angle) * 4096));
            cameraTrackAim(&motion.aim, view, actor, true, row.dt);
        }
        if (shot.active) {
            manual++;
            fixed += room == LockerCameraFixed;
            int watch = difference(row.watch, (CameraVector){shot.target.watchX,shot.target.watchY,shot.target.watchZ});
            if (watch > largestWatch) largestWatch = watch;
        }
        int eye = difference(motion.eye, row.eye), target = difference(motion.target, row.target);
        int pitch = angleDifference(motion.aim.pitch, row.pitch), yaw = angleDifference(motion.aim.yaw, row.yaw);
        if (eye > largestEye) largestEye = eye;
        if (target > largestTarget) largestTarget = target;
        if (pitch > largestAngle) largestAngle = pitch;
        if (yaw > largestAngle) largestAngle = yaw;
        if (eye > 16 || target || pitch > 16 || yaw > 16)
            fprintf(stderr, "frame %u eye %d target %d aim %d %d\n", row.frame, eye, target, pitch, yaw);
        samples++;
        previous = row;
    }
    printf("%u updates, %u manual, %u fixed, %u road warps, max eye %d target %d watch %d aim %d\n",
           samples, manual, fixed, releases, largestEye, largestTarget, largestWatch, largestAngle);
    unsigned expectedReleases = story == CatLockerOpened ? 0 : 1;
    return !ferror(trace) && manual > 20 && (story || fixed) && releases == expectedReleases &&
           largestEye <= 16 && !largestTarget && !largestWatch && largestAngle <= 16;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fputs("Usage: locker_camera camera.dat trace.log 0|1|3\n", stderr);
        return 2;
    }
    unsigned phase;
    char trailing;
    if (sscanf(argv[3], "%u%c", &phase, &trailing) != 1 ||
        (phase != 0 && phase != CatLockerOpened && phase != (CatLockerOpened | LockerBodyFell)))
        return 2;
    FILE *data = fopen(argv[1], "rb"), *trace = fopen(argv[2], "r");
    if (!data || !trace) {
        perror(data ? argv[2] : argv[1]);
        if (data) fclose(data);
        if (trace) fclose(trace);
        return 2;
    }
    bool passed = compare(data, trace, phase);
    fclose(trace);
    fclose(data);
    return !passed;
}
