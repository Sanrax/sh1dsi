#include <nds.h>
#include <stdio.h>

enum { FogShift = 9, FogOffset = 0, Near = 1024, Far = 16*4096 };

static const uint8_t densities[32] = {
    0, 0, 0, 0, 5, 11, 16, 21, 26, 32, 37, 42, 48, 53, 58, 64,
    69, 74, 79, 85, 90, 95, 101, 106, 111, 116, 122, 127, 127, 127, 127, 127
};

static const uint16_t depths[12] = {
    3072, 4096, 6144, 8192, 12288, 16384, 20480, 24576, 25600, 26624, 27648, 32768
};

static void panel(int x, int depth, bool fogged)
{
    // The modelview doubles this half-size geometry. The frustum has
    // a horizontal slope of 1 and a vertical slope of 3/4.
    int left = ((x-260)*depth) >> 13;
    int right = ((x+260)*depth) >> 13;
    int high = ((fogged ? 2048 : -512)*depth) >> 13;
    int low = ((fogged ? 512 : -2048)*depth) >> 13;
    int z = -depth/2;

    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | (fogged ? POLY_FOG : 0));
    glBegin(GL_QUADS);
    glVertex3v16(left, low, z);
    glVertex3v16(right, low, z);
    glVertex3v16(right, high, z);
    glVertex3v16(left, high, z);
    glEnd();
}

int main(void)
{
    lcdMainOnTop();
    videoSetModeSub(MODE_0_2D);
    setBrightness(2, -16);
    if (!isDSiMode()) {
        consoleDemoInit();
        puts("DSi mode required");
        for (;;) swiWaitForVBlank();
    }

    videoSetMode(MODE_0_3D);
    glInit();
    glViewport(0, 0, 255, 191);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustumf32(-Near, Near, -3*Near/4, 3*Near/4, Near, Far);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glScalef32(8192, 8192, 8192);

    glDisable(GL_FOG_ONLY_ALPHA);
    glClearColor(0, 0, 0, 31);
    glClearDepth(0x7fff);
    glClearFogEnable(false);
    glFogColor(0, 0, 0, 31);
    glFogShift(FogShift);
    glFogOffset(FogOffset);
    for (unsigned i = 0; i < sizeof densities; i++) glFogDensity(i, densities[i]);

    bool fog = true;
    for (;;) {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & KEY_A) fog = !fog;
        if (fog) glEnable(GL_FOG);
        else glDisable(GL_FOG);

        glColor(RGB15(31, 31, 31));
        for (unsigned i = 0; i < sizeof depths/sizeof depths[0]; i++) {
            int x = (2*(int)i+1)*4096/12-4096;
            panel(x, depths[i], true);
            panel(x, depths[i], false);
        }
        glFlush(GL_WBUFFERING);
    }
}
