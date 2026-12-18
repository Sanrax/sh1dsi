// Run from the asset directory. Simulate the ARM7 channel allocator.
#include "audio.h"
#include "music.h"
#include <assert.h>
#include <string.h>

static unsigned active, peak, now, starts, bends, reads, fences, panChanges;
static bool damage;
static FILE *openScore(const char *name)
{
    char path[32];
    snprintf(path, sizeof path, "%s.dat", name);
    FILE *file = fopen(path, "rb");
    assert(file);
    reads++;
    if (!damage) return file;
    FILE *bad = tmpfile();
    assert(bad);
    unsigned offset = 0;
    for (int c; (c = fgetc(file)) != EOF; offset++)
        fputc(offset >= 28 && offset <= 29 ? 255 : c, bad);
    fclose(file);
    rewind(bad);
    return bad;
}

uint64_t systemCounterGetTicks(void) { return now; }
uint32_t getBatteryLevel(void) { return ++fences; }

int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate, uint8_t volume,
                    uint8_t pan, bool loop, uint16_t repeat)
{
    assert(format == 1 && pcm && bytes && !(((uintptr_t)pcm|bytes)&3));
    assert(rate >= 512 && volume <= 127 && pan <= 127 && (loop || !repeat));
    volatile uint8_t last = ((const uint8_t *)pcm)[bytes+4*repeat-1];
    (void)last;
    for (unsigned i = 0; i < 16; i++) {
        if (active & (1u<<i)) continue;
        active |= 1u<<i;
        unsigned count = __builtin_popcount(active);
        if (count > peak) peak = count;
        starts++;
        return i;
    }
    return -1;
}

void soundSetVolume(int ch, uint8_t vol) { assert((active & (1u<<ch)) && vol <= 127); }
void soundSetPan(int ch, uint8_t pan) { assert((active & (1u<<ch)) && pan <= 127); panChanges++; }
void soundSetFreq(int ch, uint16_t rate) { assert((active & (1u<<ch)) && rate >= 512); bends++; }
void soundKill(int ch) { assert(active & (1u<<ch)); active &= ~(1u<<ch); }

static void advance(unsigned steps, bool menu)
{
    for (unsigned i = 0; i < steps; i++) {
        now += 16667;
        musicUpdate(menu);
    }
}

int main(void)
{
    assert(musicInit(openScore));
    assert(musicRoomMask(39)==2 && musicRoomMask(32)==4 && musicRoomMask(60)==0);
    assert(musicSelect(MapSchoolUpper,openScore));
    musicTarget(musicRoomMask(39),409,0);
    advance(350,false);
    assert(active);
    assert(musicSelect(MapSchoolGround,openScore) && reads==2);
    musicTarget(musicRoomMask(32),409,0);
    advance(610,false);
    advance(150,true);
    audioMix(true,0,16);
    assert(panChanges);
    audioMix(false,16,0);
    musicTarget(1,409,0);
    advance(610,false);
    assert(!active);
    musicStop();
    damage = true;
    assert(!musicSelect(MapSchoolUpper,openScore));
    damage = false;
    const int maps[] = {Map0S00,Map0S01,3,4,5,6,8,9,10,11};
    for (unsigned i=0; i<sizeof maps/sizeof *maps; i++) {
        peak = starts = bends = 0;
        assert(musicSelect(maps[i],openScore));
        musicTarget(254,409,0);
        now += 900000;
        advance(5300,false);
        unsigned before = starts;
        advance(5300,false);
        assert(peak && peak <= 10 && starts > before);
        assert((maps[i] == MapSchoolBoss || maps[i] == Map0S01) == (bends != 0));
        printf("overlay %d peak %u starts %u bends %u\n",maps[i],peak,starts,bends);
        unsigned old = fences;
        musicStop();
        assert(!active && fences==old+1);
    }
    peak = starts = bends = 0;
    assert(musicSelectSong(30,openScore));
    unsigned files = reads;
    musicTarget(1,1363,0);
    advance(30,false);
    assert(!active);
    assert(musicSelectSong(30,openScore) && reads == files);
    musicTarget(256,240*4096,0);
    advance(1615,false);
    unsigned first = starts;
    advance(1615,false);
    assert(first && starts > first && peak <= 10 && !bends);
    printf("Cafe attack peak %u starts %u\n",peak,starts);
    musicTarget(1,512,0);
    advance(480,false);
    assert(!active);
    musicStop();
}
