#include <math.h>
#include <nds.h>
#include <stdlib.h>
#include "fixed_angle.h"

enum { Pairs = 256, Repetitions = 64 };
static struct { int x, z; } points[Pairs];
volatile uint32_t benchmark[5];
static volatile int used;

static __attribute__((noinline)) int previous(int x, int z)
{
    return (int)(atan2f(x,z)*(4096.0f/(2*3.141592653589793f))) & 4095;
}

static __attribute__((noinline)) int fixed(int x, int z)
{
    return fixedAngle(x, z)&4095;
}

static uint32_t elapsed(int (*angle)(int,int))
{
    swiWaitForVBlank();
    uint64_t start = systemCounterGetTicks();
    int total = 0;
    for (unsigned n = 0; n < Repetitions; n++)
        for (unsigned i = 0; i < Pairs; i++) total += angle(points[i].x, points[i].z);
    used = total;
    return systemCounterGetTicks()-start;
}

int main(void)
{
    if (!isDSiMode()) for (;;) swiWaitForVBlank();
    systemCounterSetup();
    uint32_t random = 0x1624e;
    unsigned different = 0, largest = 0;
    for (unsigned i = 0; i < Pairs; i++) {
        random = random*1664525u+1013904223u;
        points[i].x = (int)(random>>10)-2097152;
        random = random*1664525u+1013904223u;
        points[i].z = (int)(random>>10)-2097152;
        unsigned error = abs(((fixed(points[i].x,points[i].z)-previous(points[i].x,points[i].z)+2048)&4095)-2048);
        different += error != 0;
        if (error > largest) largest = error;
    }
    benchmark[0] = elapsed(previous);
    benchmark[1] = elapsed(fixed);
    benchmark[2] = different;
    benchmark[3] = largest;
    benchmark[4] = Pairs*Repetitions;
    consoleDemoInit();
    printf("%lu direction calls\n", (unsigned long)benchmark[4]);
    printf("Software angle %lu ticks\n", (unsigned long)benchmark[0]);
    printf("Fixed angle %lu ticks\n", (unsigned long)benchmark[1]);
    printf("%u/%u differences, max %u Q12\n", different, Pairs, largest);
    for (;;) swiWaitForVBlank();
}
