// Compare both fixed MAP1_S00 tower roads with USA 1.1.
#include "camera.h"
#include <stdlib.h>
#include <string.h>

static int vectorError(CameraVector a, CameraVector b)
{
    int x = abs(a.x - b.x), y = abs(a.y - b.y), z = abs(a.z - b.z);
    if (y > x) x = y;
    return z > x ? z : x;
}

static int angleError(int a, int b)
{
    return abs(((a - b + 2048) & 4095) - 2048);
}

static bool compare(const CameraRoads *roads, FILE *trace, unsigned counts[2])
{
    char line[512];
    unsigned frame = 0, room = 0;
    int road = CameraNoRoad;
    CameraSubject subject;
    CameraVector eye, watch;
    int eyeError = 0, watchError = 0, aimError = 0;
    while (fgets(line, sizeof line, trace)) {
        if (!strncmp(line, "vc ", 3)) {
            unsigned overlay;
            if (sscanf(line, "vc %u %u %u %d %d %*d %*d %d %d %d %d %d %d %d %d %*d %d",
                       &frame, &overlay, &room, &subject.position.x, &subject.position.z, &road,
                       &eye.x, &eye.y, &eye.z, &watch.x, &watch.y, &watch.z, &subject.topY,
                       &subject.heading) != 14 || overlay != 3 || (room != 20 && room != 21) || road < 0)
                frame = 0;
            continue;
        }
        if (!frame || strncmp(line, "vcp ", 4)) continue;
        unsigned readFrame, flags;
        int pitch, yaw;
        if (sscanf(line, "vcp %u %u %d %d %d %*d %*d %d %d", &readFrame, &flags, &subject.position.y,
                   &subject.speed, &subject.angularSpeed, &pitch, &yaw) != 7 || readFrame != frame)
            return false;
        if (flags & 3) continue;
        CameraMotion motion = {0};
        int selected = cameraSelectRoad(roads, CameraNoRoad, subject.position.x, subject.position.z,
                                        subject.heading, false);
        if (selected != road || road != (room == 20 ? 52 : 53) ||
            !cameraTickRoad(&motion, roads, road, &subject, 4096/60, false)) return false;
        CameraPose view = cameraRoadWatch(motion.road, motion.eye, subject.position.x, subject.position.z,
                                         subject.position.y, 0, 4096);
        cameraTrackAim(&motion.aim, view, &subject, false, 0);
        int eyeDiff = vectorError(motion.eye, eye);
        int watchDiff = vectorError((CameraVector){view.watchX, view.watchY, view.watchZ}, watch);
        int pitchDiff = angleError(motion.aim.pitch, pitch), yawDiff = angleError(motion.aim.yaw, yaw);
        if (eyeDiff > eyeError) eyeError = eyeDiff;
        if (watchDiff > watchError) watchError = watchDiff;
        if (pitchDiff > aimError) aimError = pitchDiff;
        if (yawDiff > aimError) aimError = yawDiff;
        counts[room - 20]++;
    }
    printf("Maximum eye %d, watch %d and aim %d Q12 units\n", eyeError, watchError, aimError);
    return !ferror(trace) && !eyeError && watchError <= 16 && aimError <= 4;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    FILE *data = fopen(argv[1], "rb");
    if (!data) return 2;
    CameraRoads roads;
    bool valid = cameraLoadRoads(data, 3, &roads);
    if (fclose(data) || !valid) return 2;
    unsigned counts[2] = {0};
    for (int i = 2; i < argc; i++) {
        FILE *trace = fopen(argv[i], "r");
        if (!trace) return 2;
        if (!compare(&roads, trace, counts)) valid = false;
        if (fclose(trace)) valid = false;
    }
    printf("%u main tower and %u far tower samples\n", counts[0], counts[1]);
    return !(valid && counts[0] && counts[1]);
}
