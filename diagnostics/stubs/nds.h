#ifndef SH1_HOST_NDS_STUB_H
#define SH1_HOST_NDS_STUB_H

#include <stdbool.h>
#include <stdint.h>

enum { SoundFormat_16Bit = 1 };
int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate, uint8_t volume,
                    uint8_t pan, bool loop, uint16_t repeat);
void soundKill(int channel);
void soundSetVolume(int channel, uint8_t volume);
void soundSetPan(int channel, uint8_t pan);
uint32_t getBatteryLevel(void);

int sinLerp(int angle);
int cosLerp(int angle);
unsigned sqrt32(unsigned value);

#endif
