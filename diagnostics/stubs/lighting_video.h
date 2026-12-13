// Host interface for lighting.c, injected with -include.
#include <nds.h>
#define ARM_CODE
#define RGB15(r,g,b) ((r) | ((g)<<5) | ((b)<<10))
enum { GL_FOG = 1, POLY_FOG = 2, BgType_Bmp8, BgSize_B8_256x256, BLEND_ALPHA, BLEND_SRC_BG2, BLEND_DST_BG0 };
extern uint16_t REG_BLDCNT, REG_BLDALPHA, BG_PALETTE[256];
void bgHide(int);
void bgSetPriority(int, int);
int bgInitHidden(int,int,int,int,int);
uint16_t *bgGetGfxPtr(int);
void dmaFillHalfWords(int, void *, unsigned);
void bgShow(int);
void glClearColor(unsigned,unsigned,unsigned,unsigned);
void glFogColor(unsigned,unsigned,unsigned,unsigned);
void glFogShift(unsigned);
void glFogOffset(unsigned);
void glFogDensity(unsigned,unsigned);
void glEnable(unsigned);
void glDisable(unsigned);
