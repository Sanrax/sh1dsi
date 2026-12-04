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

static bool readHead(FILE *file, char *line, size_t size, unsigned frame,
                     CameraHead *head, bool *nearEnemy, CameraFocus *focus, int *targetRoll, int *roll)
{
    unsigned sampled, status, enemy;
    int matrix[9];
    if (!fgets(line, size, file) || sscanf(line, "vca %u", &sampled) != 1 || sampled != frame ||
        !fgets(line, size, file) ||
        sscanf(line, "vch %u %u %d %u %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
               &sampled,&status,&head->heading,&enemy,&focus->distance,&head->position.x,&head->position.y,&head->position.z,
               targetRoll,roll,&matrix[0],&matrix[1],&matrix[2],&matrix[3],&matrix[4],&matrix[5],&matrix[6],&matrix[7],&matrix[8]) != 19 ||
        sampled != frame) return false;
    static const CameraHeadMotion motion[] = {
        [2] = CameraHeadWalk, [3] = CameraHeadRun, [12] = CameraHeadTurn, [13] = CameraHeadTurn,
        [17] = CameraHeadLook, [22] = CameraHeadFall, [23] = CameraHeadFall, [26] = CameraHeadIdle
    };
    status >>= 1;
    head->motion = status < sizeof motion/sizeof motion[0] ? motion[status] : CameraHeadOther;
    for (unsigned n = 0; n < 9; n++) head->rotation[n/3][n%3] = matrix[n];
    *nearEnemy = enemy;
    return true;
}

static bool compare(const CameraRoads *roads, FILE *file, unsigned overlay, unsigned room,
                    bool needsHandoff, bool useHead)
{
    char line[512];
    Sample row = {0}, previous = {0};
    CameraDoorRail rail = {0};
    CameraMotion motion = {0};
    CameraHead previousHead = {0};
    unsigned railFrames = 0, handoff = 0, visits = 0, handoffError = 0, targetError = 0, eyeError = 0, watchError = 0, aimError = 0;
    unsigned blended = 0, blendedError = 0, targetRollError = 0, rollError = 0;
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
            unsigned frame, flags;
            if (sscanf(line, "vcp %u %u %d %d %d %*d %*d %d %d", &frame, &flags,
                       &actor->position.y, &actor->speed, &actor->angularSpeed, &row.pitch, &row.yaw) != 7 ||
                frame != row.frame) return false;
            CameraHead head;
            CameraFocus focus = {0};
            bool nearEnemy = false;
            int targetRoll = 0, roll = 0;
            if (useHead && !readHead(file, line, sizeof line, frame, &head, &nearEnemy, &focus, &targetRoll, &roll))
                return false;
            if (row.overlay != overlay || row.room != room || (unsigned)row.road >= roads->count) {
                rail = (CameraDoorRail){0};
                motion = (CameraMotion){0};
                previous = (Sample){0};
                continue;
            }
            // VC_WARP_CAM_TGT_F can be observed before vcExecCamera publishes
            // the new aim. Compare the complete rail update on the next sample.
            if (row.rail && previous.rail && (flags & 16)) continue;
            if (useHead) {
                CameraHead captured = head;
                // The player can publish its next transform before vcWork updates.
                if (((head.heading-actor->heading)&4095) && !((previousHead.heading-actor->heading)&4095)) {
                    head = previousHead;
                    head.position = captured.position;
                }
                previousHead = captured;
            }
            if (!motion.active) {
                if (!row.rail) continue;
                int selected = cameraSelectRoad(roads, CameraNoRoad, actor->position.x,
                                                actor->position.z, actor->heading, false);
                if (selected != row.road) {
                    fprintf(stderr, "frame %u: arrival selected road %d, expected %d\n", frame, selected, row.road);
                    return false;
                }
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
            int weight = useHead && motion.active && rail.active ?
                cameraDoorHeadWeight(motion.eye, &head, nearEnemy ? &focus : NULL) : 0;
            bool onRail = cameraTickDoorRail(&rail, &motion, road, actor, NULL, row.dt, false, &watch);
            if (onRail != !!row.rail) {
                fprintf(stderr, "rail mismatch at %u, pose (%d,%d), heading %d\n", frame, actor->position.x, actor->position.z, actor->heading);
                return false;
            }
            if (!onRail) {
                if (!cameraTickRoad(&motion, roads, row.road, actor, row.dt, false)) return false;
                handoff++;
            } else {
                CameraHeadWatch look = weight ? cameraBlendDoorHead(&watch, &head, weight, nearEnemy) : (CameraHeadWatch){0};
                unsigned diff = error((CameraVector){watch.watchX, watch.watchY, watch.watchZ}, row.watch);
                if (diff > watchError) watchError = diff;
                if (weight) {
                    blended++;
                    if (diff > blendedError) blendedError = diff;
                }
                cameraTrackDoorAim(&motion.aim, watch, actor, look, row.dt);
                unsigned targetRollDifference = abs(look.roll-targetRoll), rollDifference = abs(motion.aim.roll-roll);
                if (targetRollDifference > targetRollError) targetRollError = targetRollDifference;
                if (rollDifference > rollError) rollError = rollDifference;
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
    if (useHead) printf("%u head blends, largest blended watch error %u, roll target %u, roll %u\n",
                        blended, blendedError, targetRollError, rollError);
    bool south = overlay == 3 && room == 13;
    // The rail position is independent of the original head-pose watch effect.
    unsigned watchLimit = useHead ? 360 : south ? 960 : 512;
    unsigned aimLimit = useHead ? 6 : south ? 52 : 16;
    if (useHead && (!blended || targetRollError > 5 || rollError > 4)) return false;
    return !ferror(file) && visits && railFrames > 15 && (!needsHandoff || handoff) && targetError <= 16 && eyeError <= 16 &&
           watchError <= watchLimit && aimError <= aimLimit && handoffError <= 96;
}

int main(int argc, char **argv)
{
    static const struct {
        const char *option;
        unsigned overlay, room;
        bool needsHandoff;
    } routes[] = {
        {"--east", CameraNormalSchoolUpper, 31, true},
        {"--school-corridor", CameraNormalSchoolUpper, 32, true},
        {"--north", 3, 16, true},
        {"--south", 3, 13, true},
        {"--school-landing", 3, 12, true},
        {"--school-basement", 3, 3, true},
        {"--restored-basement", 9, 3, true},
        {"--restored-landing", 9, 12, true},
        {"--courtyard", 3, 23, true},
        {"--otherworld-north", 5, 16, false},
        {"--otherworld-lobby", 5, 15, true},
        {"--otherworld-courtyard", 5, 23, true},
        {"--otherworld-east-hall", 5, 12, true},
        {"--otherworld-west-hall", 5, 11, false},
        {"--otherworld-south-hall", 5, 13, true},
        {"--otherworld-basement", 5, 3, true},
        {"--otherworld-upper-west", 6, 30, false},
        {"--otherworld-upper-east", 6, 31, false},
        {"--otherworld-upper-south", 6, 32, false},
        {"--otherworld-upper-north", 6, 33, false},
        {"", CameraNormalSchoolUpper, 33, false},
    };
    unsigned route = sizeof routes/sizeof routes[0]-1;
    int first = 1;
    for (unsigned i = 0; argc > 1 && i < route; i++) {
        if (strcmp(argv[1], routes[i].option)) continue;
        route = i;
        first++;
    }
    bool head = argc > first && !strcmp(argv[first], "--head");
    first += head;
    if (argc < first + 2) {
        fprintf(stderr, "Usage: %s [--east|--school-corridor|--north|--south|--school-landing|--restored-landing|--school-basement|--restored-basement|--courtyard|--otherworld-north|--otherworld-lobby|"
                        "--otherworld-courtyard|--otherworld-east-hall|--otherworld-west-hall|--otherworld-south-hall|"
                        "--otherworld-basement|--otherworld-upper-west|--otherworld-upper-east|--otherworld-upper-south|--otherworld-upper-north] "
                        "[--head] camera.dat trace.log [trace.log ...]\n", argv[0]);
        return 2;
    }
    FILE *data = fopen(argv[first], "rb");
    if (!data) return 2;
    CameraRoads roads;
    bool valid = cameraLoadRoads(data, routes[route].overlay, &roads);
    fclose(data);
    if (!valid) return 2;
    for (int i = first + 1; i < argc; i++) {
        FILE *trace = fopen(argv[i], "r");
        if (!trace) return 2;
        printf("%s\n", argv[i]);
        if (!compare(&roads, trace, routes[route].overlay, routes[route].room, routes[route].needsHandoff, head))
            valid = false;
        fclose(trace);
    }
    return !valid;
}
