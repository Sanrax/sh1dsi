// SPDX-License-Identifier: GPL-3.0-only
// Portions derived from WorldEnv_Update and func_80057658.
// Copyright (C) 2026 shdecompilations
#include <string.h>
#include <nds.h>
#include "lighting.h"

enum { FullBeam = 15 };
static uint32_t projection[512];
static uint16_t shading[256];
static int beam = FullBeam, previousBeam = -1;
static bool enabled = true;
static int intensity, ambient, shadedBeam;
static Flashlight shadedLamp;
static const RoomEnvironment *environment;
static EnvironmentPair roomPair;
static const EnvironmentPreset *off, *on;
static const int16_t *pointOrigin;
static int pointLight = -1, shadedPoint = -1;
static int lightMode, previousDirection;
static int direction[3];
static bool flash, previousFlash;
static bool fog;
static uint8_t clearColor[3];

static void invalidate(void)
{
    previousBeam = shadedBeam = shadedPoint = -1;
    previousDirection = -1;
}

void lightingOverride(EnvironmentPair pair)
{
    if (!pair.off && !pair.on) pair = roomPair;
    off = environmentPreset(pair.off);
    on = environmentPreset(pair.on);
    invalidate();
}

bool lightingEnter(MapOverlay map, EnvironmentPair override, const int16_t origin[3])
{
    environment = environmentForMap(map);
    if (!environment) return false;
    roomPair = override.on || override.off ? override : environment->presets;
    lightingOverride(roomPair);
    if (!on || !off) return false;
    pointOrigin = origin;
    flash = previousFlash = false;
    if (!projection[8]) {
        // H=16 in the PS1 lighting projection. The divide caps at 2.0.
        for (unsigned i = 0; i < 512; i++)
            projection[i] = i <= 8 ? 0x1ffff : (16u << 16)/i;
    }
    return true;
}

void lightingReset(bool value)
{
    enabled = value;
    beam = value ? FullBeam : 0;
    invalidate();
}

bool lightingInterior(void) { return environmentInterior(environment); }
bool lightingBrightness(void) { return (beam*2 < FullBeam ? off : on)->flags & EnvBrightness; }
bool lightingAllowsFlashlight(void) { return (off->flags | on->flags) & EnvFlashlight; }
void lightingFlash(void) { flash = lightingAllowsFlashlight(); }

bool lightingTick(bool toggle)
{
    if (toggle) enabled = !enabled;
    int target = enabled ? FullBeam : 0;
    if (beam == target) return flash || previousFlash;
    beam += enabled ? 1 : -1;
    return true;
}

bool lightingEnabled(void) { return enabled; }

void lightingEnableFlashlight(void)
{
    enabled = true;
}

void lightingExtinguishFlashlight(void)
{
    enabled = false;
    beam = 0;
}

void lightingScreen(bool active, int border)
{
    static int backdrop = -1, previousBorder = -1;
    if (!active) {
        if (previousBorder >= 0) {
            bgHide(backdrop);
            bgSetPriority(0, 1);
            REG_BLDCNT = 0;
            previousBorder = -1;
        }
        return;
    }
    if (border == previousBorder) return;
    if (backdrop < 0)
        backdrop = bgInitHidden(2, BgType_Bmp8, BgSize_B8_256x256, 4, 0);
    uint16_t *mask = bgGetGfxPtr(backdrop);
    dmaFillHalfWords(0, mask, border*256);
    dmaFillHalfWords(0xffff, mask+border*128, (192-2*border)*256);
    dmaFillHalfWords(0, mask+(192-border)*128, border*256);
    // The original brightness pass adds three RGB555 steps in the viewport.
    BG_PALETTE[255] = RGB15(3, 3, 3);
    bgSetPriority(0, 2);
    bgSetPriority(backdrop, 1);
    REG_BLDALPHA = 16 | (16 << 8);
    REG_BLDCNT = BLEND_ALPHA | BLEND_SRC_BG2 | BLEND_DST_BG0;
    bgShow(backdrop);
    previousBorder = border;
}

static int interpolate(int from, int to, int weight)
{
    return from + (to-from)*weight/FullBeam;
}

static unsigned component(unsigned level)
{
    return level < 31 ? level : 31;
}

static void updateEnvironment(unsigned roadLight)
{
    const EnvironmentPreset *a = off, *b = on;
    // WorldEnv_Update uses preset 8 for one frame in darkness.
    bool dark = (beam*2 < FullBeam ? off : on)->flags & EnvDark;
    if (flash && dark) a = b = environmentPreset(PresetFlash);
    lightMode = beam ? b->light : a->light;
    intensity = interpolate(a->spot, b->spot, beam);
    if (flash && !dark) intensity += 1228;
    ambient = interpolate(a->ambient, b->ambient, beam) >> 5;
    int limit = interpolate(a->limit, b->limit, beam);
    unsigned tint[3];
    for (unsigned i = 0; i < 3; i++) {
        tint[i] = interpolate(a->tint[i], b->tint[i], beam) >> 5;
        clearColor[i] = interpolate(a->color[i], b->color[i], beam) >> 3;
    }
    for (int i = 0; i < 256; i++) {
        unsigned level = i < limit ? i : limit;
        shading[i] = RGB15(component((tint[0]*level+256)>>9), component((tint[1]*level+256)>>9),
                           component((tint[2]*level+256)>>9));
    }
    if (lightMode == LightDirectional) {
        // VC_ROAD_DATA low nibble selects the directional light in func_8003F4DC.
        static const int16_t yaw[] = {-1024, 0, 2218, -853, 170, 1194};
        if (roadLight >= sizeof yaw/sizeof *yaw) roadLight = 0;
        if (!roadLight) intensity = 0;
        int pitch = roadLight == 1 ? 170 : 227;
        int horizontal = intensity*cosLerp(pitch*8)>>12;
        direction[0] = horizontal*sinLerp(yaw[roadLight]*8)>>12;
        direction[1] = intensity*sinLerp(pitch*8)>>12;
        direction[2] = horizontal*cosLerp(yaw[roadLight]*8)>>12;
    }
    fog = beam == FullBeam ? b->fog : a->fog || b->fog;
    if (fog) {
        int weight = beam;
        if (a->fog && !b->fog) weight = beam*2 > FullBeam ? beam*2-FullBeam : 0;
        unsigned distance = interpolate(a->distance, b->distance, weight) >> 4;
        glFogColor(clearColor[0], clearColor[1], clearColor[2], 31);
        // At shift 8 each W-buffer entry spans a metre. Widen the step for
        // longer transition distances so the complete ramp fits 32 entries.
        unsigned shift = 8, step = 256;
        while (32*step < distance) { step *= 2; shift--; }
        glFogShift(shift);
        glFogOffset(0);
        for (unsigned i = 0; i < 32; i++)
            glFogDensity(i, environmentFogDensity(distance, (i+1)*step));
    }
    shadedBeam = shadedPoint = -1;
}

unsigned lightingPrepare(int pointIntensity, bool blackBackdrop, unsigned roadLight)
{
    pointLight = pointIntensity;
    if (on->light != LightDirectional) roadLight = 0;
    if (beam != previousBeam || flash != previousFlash || (int)roadLight != previousDirection) {
        updateEnvironment(roadLight);
        previousDirection = roadLight;
        previousBeam = beam;
        previousFlash = flash;
    }
    flash = false;
    if (blackBackdrop) glClearColor(0,0,0,31);
    else glClearColor(clearColor[0],clearColor[1],clearColor[2],31);
    if (fog) glEnable(GL_FOG);
    else glDisable(GL_FOG);
    return fog ? POLY_FOG : 0;
}

uint16_t lightingActorColor(void)
{
    int level = ambient;
    if (pointLight >= 0) level += pointLight/112;
    else if (lightMode == LightSpot) level += intensity*65/2867;
    return shading[level < 255 ? level : 255];
}

static inline int screenCue(int dot, unsigned perspective)
{
    if (dot <= 0) return 0;
    int cue = (dot * (int)perspective) >> 16;
    return cue < 2047 ? cue : 2047;
}

static inline uint16_t vertexColor(const LitPoint *v, const Flashlight *lamp,
                                   unsigned positionShift)
{
    int x = (v->x >> positionShift)-lamp->x;
    int y = -(v->y >> positionShift)-lamp->y;
    int z = -(v->z >> positionShift)-lamp->z;
    unsigned depth = (x*x + y*y + z*z) >> 12;
    unsigned shift = depth >= 512 ? 23-__builtin_clz(depth) : 0;
    unsigned perspective = projection[depth >> shift] >> shift;
    int along = screenCue((lamp->dx*x + lamp->dy*y + lamp->dz*z) >> 12, perspective);
    int facing = screenCue((v->nx*x + v->ny*y + v->nz*z) >> 7, perspective);
    int depthCue = (perspective * (intensity >> 8)) >> 12;
    int highlight = ((facing*(along+(depthCue >> 4))) >> 5)-16;
    int spill = (along >> 1)+(depthCue >> 2);
    int light = ambient + (highlight > 0 ? highlight : 0) + (spill < 48 ? spill : 48);
    return shading[light < 255 ? light : 255];
}

ARM_CODE void lightingShade(const LitPoint *points, uint16_t *colors, unsigned count,
                            const Flashlight *lamp, unsigned positionShift)
{
    if (pointLight >= 0) {
        if (shadedPoint == pointLight) return;
        shadedPoint = pointLight;
        shadedBeam = -1;
        for (unsigned i = 0; i < count; i++) {
            const LitPoint *p = &points[i];
            int dx = (p->x >> positionShift)-pointOrigin[0];
            int dy = -(p->y >> positionShift)-pointOrigin[1];
            int dz = -(p->z >> positionShift)-pointOrigin[2];
            unsigned distance = dx*dx+dy*dy+dz*dz;
            unsigned light = ((unsigned)pointLight/128)*32768/(32768+distance/12);
            light = ambient + light*4;
            colors[i] = shading[light < 255 ? light : 255];
        }
        return;
    }
    if (shadedBeam == beam && (lightMode != LightSpot || !memcmp(&shadedLamp, lamp, sizeof *lamp)))
        return;
    shadedBeam = beam;
    shadedLamp = *lamp;
    if (lightMode == LightDirectional && intensity) {
        for (unsigned i = 0; i < count; i++) {
            const LitPoint *p = &points[i];
            int dot = (p->nx*direction[0] + p->ny*direction[1] + p->nz*direction[2]) >> 12;
            int light = ambient + (dot > 0 ? dot : 0);
            colors[i] = shading[light < 255 ? light : 255];
        }
    } else if (intensity) {
        for (unsigned i = 0; i < count; i++) colors[i] = vertexColor(&points[i], lamp, positionShift);
    } else {
        uint16_t color = shading[ambient < 255 ? ambient : 255];
        for (unsigned i = 0; i < count; i++) colors[i] = color;
    }
}
