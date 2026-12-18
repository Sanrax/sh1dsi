// Run beside the converted radio.dat. A mock ARM7 allocates the first idle channel.
#include "radio.h"
#include "audio.h"
#include "enemy.h"
#include <assert.h>
#include <math.h>
#include <string.h>

static unsigned count, starts, queries, active;
static uint8_t volumes[16], pans[16];
static EnemyRadioSource actors[EnemyRadioLimit];
static bool interior;

unsigned sqrt32(unsigned value) { return sqrt(value); }
unsigned enemyRadioSources(int x, int z, bool lowVisibility, EnemyRadioSource out[EnemyRadioLimit])
{
    assert(!x && !z && lowVisibility == interior);
    queries++;
    memcpy(out, actors, sizeof actors);
    return count;
}

int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate,
                    uint8_t volume, uint8_t pan, bool loop, uint16_t repeat)
{
    assert(pcm && format == 1 && bytes && rate && volume <= 127 && pan <= 127);
    if (loop) {
        if (rate == 12371) assert(bytes == 16072-112 && repeat == 28);
        else assert(rate == 10982 && bytes == 31192-224 && repeat == 56);
    }
    for (int i = 0; i < 16; i++) {
        if (active & (1u<<i)) continue;
        starts++;
        active |= 1u<<i;
        volumes[i] = volume;
        pans[i] = pan;
        return i;
    }
    return -1;
}

uint32_t getBatteryLevel(void) { return 0; }
void soundKill(int ch) { assert(active & (1u<<ch)); active &= ~(1u<<ch); }
void soundSetVolume(int ch, uint8_t volume) { assert(active & (1u<<ch)); volumes[ch] = volume; }
void soundSetPan(int ch, uint8_t pan) { assert(active & (1u<<ch)); pans[ch] = pan; }

int main(void)
{
    FILE *bank = fopen("radio.dat", "rb");
    assert(bank && radioLoad(bank) && !fclose(bank));
    CameraPose camera = {.watchZ=4096};
    actors[0] = (EnemyRadioSource){0, 4096*8, 1, 64};
    actors[1] = (EnemyRadioSource){4096*12, 0, 2, 144};
    actors[2] = (EnemyRadioSource){-4096*18, 0, 3, 324};
    count = 3;
    radioTick(0, 0, &camera, true);
    assert(!queries && !active);
    radioPlace((CameraVector){0,0,8*4096},224);
    radioSceneTick(0,0,&camera);
    assert(!radioEnabled() && !queries && active==3 && volumes[0] && volumes[1]);
    unsigned near=volumes[0];
    radioPlace((CameraVector){0,0,8*4096},128);
    radioTick(0,0,&camera,true);
    assert(!queries && active==3 && volumes[0]<near && starts==2);
    radioSceneTick(0,-8*4096,&camera);
    assert(!volumes[0] && !volumes[1]);
    radioPlace((CameraVector){0},0);
    assert(!active);
    starts=0;
    radioSetEnabled(true);
    interior = true;
    radioTick(0, 0, &camera, interior);
    assert(active == 3 && volumes[0] == 14 && pans[0] == 64 && pans[1] == 127);
    EnemyRadioSource first = actors[0];
    actors[0] = actors[1];
    actors[1] = first;
    actors[1].distanceSquared = 256;
    radioTick(0, 0, &camera, interior);
    assert(!volumes[0] && pans[1] == 127 && starts == 2);
    interior = false;
    radioTick(0, 0, &camera, interior);
    assert(volumes[0] == 14 && starts == 2);
    actors[1] = actors[2];
    count = 2;
    radioTick(0, 0, &camera, interior);
    assert(pans[0] == 0 && starts == 2);
    uint32_t pcm = 0;
    int handle = -1;
    for (unsigned i = 0; i < 14; i++)
        handle = audioPlay(&pcm, sizeof pcm, 16000, 100, 64, false, 0);
    assert(active == 65535);
    int voice = audioPlayPriority(AudioDialogue, &pcm, &pcm, sizeof pcm, 16000, 90, 64, false, 0);
    radioTick(0, 0, &camera, interior);
    assert(audioOwnsChannel(voice) && volumes[0] == 90 && starts == 17);
    audioStop(handle);
    radioTick(0, 0, &camera, interior);
    assert(active == 65535 && starts == 18);
    count = 0;
    radioTick(0, 0, &camera, interior);
    assert(active == 32765 && audioOwnsChannel(voice));
    count = 1;
    radioTick(0, 0, &camera, interior);
    assert(active == 32767);
    radioSetEnabled(false);
    assert(active == 32765 && !radioEnabled());
    puts("Verified both radio loops, attenuation, slot retention, preemption, restart and shutdown.");
}
