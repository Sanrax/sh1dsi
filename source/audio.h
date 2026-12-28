#ifndef SH1_AUDIO_H
#define SH1_AUDIO_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct { uint32_t offset, bytes; uint16_t rate; uint8_t volume, pan; } AudioTone;
uint8_t *audioReadBank(FILE *file, AudioTone *tones, unsigned count, unsigned bytes);

typedef enum { AudioRadio, AudioEffect, AudioMusic, AudioDialogue } AudioPriority;
void audioMix(bool monaural, unsigned bgm, unsigned se);
int audioPlayPriority(AudioPriority priority, const void *owner, const void *pcm, uint32_t bytes,
                      uint16_t rate, uint8_t volume, uint8_t pan, bool loop, uint16_t repeat);
// For loops only. A one-shot may have ended without its handle being reused.
bool audioOwnsChannel(int handle);

int audioPlay(const void *pcm, uint32_t bytes, uint16_t rate, uint8_t volume, uint8_t pan,
              bool loop, uint16_t repeat);
int audioPlayOwned(const void *owner, const void *pcm, uint32_t bytes, uint16_t rate, uint8_t volume,
                   uint8_t pan, bool loop, uint16_t repeat);
// Maintain one loop until its owner stops it or releases the bank.
// A negative return means all channels are busy. Retry on the next update.
int audioMaintainLoop(int handle, const void *owner, const void *pcm, uint32_t bytes,
                      uint16_t rate, uint8_t volume, uint8_t pan, uint16_t repeat);
void audioStop(int handle);
void audioSetVolume(int handle, uint8_t volume);
void audioSetRate(int handle, uint16_t rate);
void audioSetPan(int handle, uint8_t pan);

// Call before freeing or overwriting any PCM owned by this buffer.
void audioStopOwner(const void *owner);
void audioFree(void *buffer);

#endif
