// Exercise immediate and reversible volume and pan updates on live voices.
#include <assert.h>
#include <nds.h>
#include "audio.h"

static unsigned volumes[16], pans[16], next;
int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate, uint8_t volume,
                    uint8_t pan, bool loop, uint16_t repeat)
{
    assert(pcm && format==SoundFormat_16Bit && bytes==8 && rate==22050 && !loop && !repeat);
    assert(next<16);
    volumes[next]=volume;
    pans[next]=pan;
    return next++;
}
void soundKill(int channel) { volumes[channel]=pans[channel]=255; }
void soundSetVolume(int channel, uint8_t v) { volumes[channel]=v; }
void soundSetPan(int channel, uint8_t v) { pans[channel]=v; }
uint32_t getBatteryLevel(void) { return 0; }

int main(void)
{
    uint8_t pcm[8]={0};
    audioMix(true,8,4);
    int track = audioPlayPriority(AudioMusic, pcm, pcm, 8, 22050, 80, 0, false, 0);
    int voice = audioPlayPriority(AudioDialogue, pcm, pcm, 8, 22050, 100, 127, false, 0);
    assert(volumes[0]==40 && volumes[1]==25 && pans[0]==64 && pans[1]==64);
    audioSetPan(track,21);
    audioSetVolume(voice,68);
    assert(pans[0]==64 && volumes[1]==17);
    audioMix(false,16,16);
    assert(volumes[0]==80 && volumes[1]==68 && pans[0]==21 && pans[1]==127);
    audioMix(false,0,8);
    assert(!volumes[0] && volumes[1]==34);
    audioStop(track);
    audioMix(true,16,0);
    assert(volumes[0]==255 && pans[0]==255 && !volumes[1]);
    puts("Verified independent mixer levels, mono, stereo restoration and stopped channels.");
}
