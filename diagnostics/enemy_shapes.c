// Compare converted Grey Child collision keys with USA 1.1 character traces.
#include "actor_collision.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { Frames = 507, Capacity = 128 };
static ActorCollisionKey keys[Capacity];
static uint8_t indices[Frames];
static unsigned count;
static int traceYaw, traceSine, traceCosine;

int sinLerp(int angle) { assert(angle == traceYaw*8); return traceSine; }
int cosLerp(int angle) { assert(angle == traceYaw*8); return traceCosine; }

static void load(const char *path)
{
    FILE *file = fopen(path, "rb");
    unsigned char header[24];
    assert(file && fread(header, sizeof header, 1, file) == 1 && !memcmp(header, "SHEF", 4));
    count = header[20]+256u*header[21];
    assert(count && count <= Capacity && header[22] == 0 && header[23] == 0);
    assert(fseek(file, -(long)(count*sizeof *keys+Frames), SEEK_END) == 0);
    assert(fread(keys, sizeof *keys, count, file) == count);
    assert(fread(indices, 1, Frames, file) == Frames && fclose(file) == 0);
}

static bool selectPair(unsigned status, int time, int alpha, int from, int relative,
                       unsigned *first, unsigned *next, unsigned *fraction)
{
    *first = time>>12;
    *next = *first+1;
    *fraction = time&4095;
    switch (status) {
    case 14: *first = 477+from; *next = 50+relative; *fraction = alpha; break;
    case 16:
    case 18: *first = 476; *next = 70; *fraction = alpha; break;
    case 17:
    case 19: *first = *next = 70; *fraction = 0; break;
    case 44: *first = *next = 362; *fraction = 0; break;
    case 60:
        if (from != 15) return false;
        *first = 69; *next = 477; *fraction = alpha;
        break;
    case 15: assert(*first >= 50 && *first <= 69); if (*first == 69) *next = *first; break;
    case 21:
    case 73: assert(*first >= 96 && *first <= 106); if (*first == 106) *next = *first; break;
    case 45: assert(*first >= 362 && *first <= 377); if (*first == 377) *next = *first; break;
    case 49: assert(*first >= 395 && *first <= 406); if (*first == 406) *next = *first; break;
    case 69:
    case 71: assert(*first >= 461 && *first <= 476); if (*first == 476) *next = *first; break;
    case 61:
    case 75: assert(*first >= 477 && *first <= 506); if (*first == 506) *next = 477; break;
    default: return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    assert(argc >= 3);
    load(argv[1]);
    unsigned comparable = 0, blends = 0, partial = 0, statusCount[96] = {0};
    for (int arg = 2; arg < argc; arg++) {
        FILE *trace = fopen(argv[arg], "r");
        assert(trace);
        char line[320];
        int previous[32][10] = {{0}};
        bool published[32] = {0};
        struct { int time, status, yaw, alpha; bool pending; } writing[32] = {{0}};
        while (fgets(line, sizeof line, trace)) {
            if (strncmp(line, "shape ", 6)) continue;
            int age, slot, status, time, alpha, from, relative, want[10];
            assert(sscanf(line+6, "%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d",
                          &age, &slot, &status, &time, &alpha, &from, &relative,
                          &traceYaw, &traceSine, &traceCosine, &want[0], &want[1], &want[2], &want[3],
                          &want[4], &want[5], &want[6], &want[7], &want[8], &want[9]) == 20);
            assert(slot >= 0 && slot < 32);
            unsigned first, next, fraction;
            if (!selectPair(status,time,alpha,from,relative,&first,&next,&fraction)) continue;
            assert(first < Frames && next < Frames && indices[first] < count && indices[next] < count);
            ActorCollisionKey key = actorCollisionBlend(&keys[indices[first]], &keys[indices[next]], fraction);
            ActorCollision posed = actorCollisionWorld(&key, (CombatPoint){3072,-256,-16384}, traceYaw);
            const int got[] = {posed.body.topY+256, posed.body.bottomY+256, posed.hit.bottomY+256, key.aimY,
                               posed.body.radius, posed.hit.radius, posed.hit.x-3072, posed.hit.z+16384,
                               posed.body.x-3072, posed.body.z+16384};
            if (writing[slot].pending) {
                assert(!memcmp(want, got, sizeof want) && writing[slot].time == time &&
                       writing[slot].status == status && writing[slot].yaw == traceYaw && writing[slot].alpha == alpha);
                writing[slot].pending = false;
            }
            if (memcmp(want, got, sizeof want)) {
                // A VBlank can interrupt Stalker_Update. Confirm the
                // shape is either the last published sample or fully
                // published in the next sample at the same pose.
                partial++;
                if (!published[slot] || memcmp(previous[slot], want, sizeof want)) {
                    writing[slot].time = time;
                    writing[slot].status = status;
                    writing[slot].yaw = traceYaw;
                    writing[slot].alpha = alpha;
                    writing[slot].pending = true;
                }
                continue;
            }
            memcpy(previous[slot], got, sizeof got);
            published[slot] = true;
            comparable++;
            blends += !(status&1);
            statusCount[status]++;
        }
        for (unsigned i = 0; i < 32; i++) assert(!writing[i].pending);
        assert(fclose(trace) == 0);
    }
    assert(statusCount[15] && statusCount[19] && statusCount[45] && statusCount[49] &&
           statusCount[61] && statusCount[69] && blends);
    printf("Matched ten collision fields across %u PS1 samples, including %u blend samples.\n", comparable, blends);
    printf("Confirmed %u VBlank samples taken inside a shape update.\n", partial);
}
