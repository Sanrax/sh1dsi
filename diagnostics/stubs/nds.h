#ifndef SH1_HOST_NDS_STUB_H
#define SH1_HOST_NDS_STUB_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef enum { GL_QUADS, GL_TRIANGLES } GL_GLBEGIN_ENUM;
extern unsigned GFX_PAL_FORMAT;
#define POLY_ALPHA(n) (n)
#define POLY_CULL_FRONT 0
static inline void DC_FlushRange(const void *address, unsigned bytes) {(void)address; (void)bytes;}
static inline void glBegin(GL_GLBEGIN_ENUM primitive) {(void)primitive;}
static inline void glEnd(void) {}
static inline void glTexCoord2t16(int u, int v) {(void)u; (void)v;}
static inline void glVertex3v16(int x, int y, int z) {(void)x; (void)y; (void)z;}
static inline void glPolyFmt(unsigned flags) {(void)flags;}

#ifdef TEST_CINEMATIC
extern uint16_t BG_PALETTE[256];
void bgHide(int bg);
void bgShow(int bg);
void setBrightness(int screen, int value);
uint16_t *bgGetGfxPtr(int bg);
void dmaFillHalfWords(int value, void *dest, unsigned size);
#endif

enum { SoundFormat_16Bit = 1 };
int soundPlaySample(const void *pcm, int format, uint32_t bytes, uint16_t rate, uint8_t volume,
                    uint8_t pan, bool loop, uint16_t repeat);
void soundKill(int channel);
void soundSetVolume(int channel, uint8_t volume);
void soundSetPan(int channel, uint8_t pan);
#ifdef TEST_MUSIC
void soundSetFreq(int channel, uint16_t rate);
uint64_t systemCounterGetTicks(void);
static inline unsigned systemCounterUsecsToTicks(unsigned us) { return us; }
#else
static inline void soundSetFreq(int channel, uint16_t rate) { (void)channel; (void)rate; }
#endif
uint32_t getBatteryLevel(void);

int sinLerp(int angle);
int cosLerp(int angle);
unsigned sqrt32(unsigned value);

extern uint8_t testVramB[], testVramD[], testVramE[];
#define VRAM_B testVramB
#define VRAM_D testVramD
#define VRAM_E testVramE
enum { VRAM_B_LCD, VRAM_B_TEXTURE_SLOT2, VRAM_D_LCD, VRAM_D_TEXTURE_SLOT1, VRAM_E_LCD, VRAM_E_TEX_PALETTE };
static inline void vramSetBankB(int mode) {(void)mode;}
static inline void vramSetBankD(int mode) {(void)mode;}
static inline void vramSetBankE(int mode) {(void)mode;}

#endif
