// SPDX-License-Identifier: GPL-3.0-only
// Portions derived from WorldEnv_Update and func_80057658.
// Copyright (C) 2026 shdecompilations
#include <string.h>
#include <nds.h>
#include "lighting.h"
#include "game_state.h"

enum { BeamStep = 256, FullBeam = 15*BeamStep };
static uint32_t projection[512];
static uint16_t shading[256], scenery[256];
static bool expanded;
static int lampLevel = FullBeam, sceneLevel = -1, previousBeam = -1;
static int blendLevel(void) { return sceneLevel >= 0 ? sceneLevel : lampLevel; }
static int intensity, ambient, shadedBeam, levelLimit;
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
    sceneLevel = -1;
    off = environmentPreset(pair.off);
    on = environmentPreset(pair.on);
    invalidate();
}

bool lightingEnter(MapOverlay map, EnvironmentPair override, const int16_t origin[3])
{
    environment = environmentForMap(map);
    if (!environment) return false;
    expanded = false;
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

// A scripted transition has its own clock, independent of the flashlight.
void lightingTransition(EnvironmentPair pair, unsigned fraction)
{
    const EnvironmentPreset *a = environmentPreset(pair.off), *b = environmentPreset(pair.on);
    if (!a || !b) return;
    if (off != a || on != b) invalidate();
    off = a;
    on = b;
    sceneLevel = fraction >= 4096 ? FullBeam : (fraction*FullBeam)>>12;
}

void lightingReset(bool value)
{
    if (value) activeGame.itemToggles &= ~FlashlightOff;
    else activeGame.itemToggles |= FlashlightOff;
    lampLevel = value ? FullBeam : 0;
    invalidate();
}

bool lightingInterior(void) { return environmentInterior(environment); }
bool lightingDark(void) { return (blendLevel()*2 < FullBeam ? off : on)->flags & EnvDark; }
bool lightingBrightness(void) { return (blendLevel()*2 < FullBeam ? off : on)->flags & EnvBrightness; }
bool lightingAllowsFlashlight(void) { return sceneLevel < 0 && ((off->flags | on->flags) & EnvFlashlight); }
void lightingFlash(void) { flash = lightingAllowsFlashlight(); }

bool lightingTick(bool toggle)
{
    if (toggle) activeGame.itemToggles ^= FlashlightOff;
    bool enabled = lightingEnabled();
    int target = enabled ? FullBeam : 0;
    if (lampLevel == target) return flash || previousFlash;
    lampLevel += enabled ? BeamStep : -BeamStep;
    return true;
}

bool lightingEnabled(void) { return !(activeGame.itemToggles & FlashlightOff); }

void lightingEnableFlashlight(void)
{
    activeGame.itemToggles &= ~FlashlightOff;
}

void lightingExtinguishFlashlight(void)
{
    activeGame.itemToggles |= FlashlightOff;
    lampLevel = 0;
}

static unsigned brightness = 3;
static bool backdropVisible;

void lightingSetBrightness(unsigned level)
{
    if (level > 7) return;
    brightness = level;
    if (backdropVisible) BG_PALETTE[255] = RGB15(level, level, level);
}

// Screen_BlackBorderDraw uses +/-96 inside the original +/-112 frame.
// The expanded DSi view has six extra rows per edge. Extend the outer
// shade through those rows, then sample the gradient every two lines.
// Bitmap OBJ substitutes 4-bit alpha for the PS1 subtractive blend.
enum { BorderHeight = 19, Bands = 7, Columns = 8, BandSprites = 2*Columns };

bool lightingInitBorders(void)
{
    // Transparent rows still consume OBJ scanline time. Stagger the
    // 8-row boxes so at most three strips overlap, keeping the visible
    // rows at 0..6, 7..8, 9..10, ... 17..18. Mirror them at the bottom.
    enum { Outer, Edge, Middle, TileCount };
    static const struct { uint8_t y, tile; bool flip; } strips[Bands] = {
        {0, Outer, false}, {1, Edge, true}, {3, Edge, true}, {8, Middle, false},
        {10, Middle, false}, {12, Middle, false}, {17, Edge, false}
    };
    u16 *tiles[TileCount];
    for (unsigned tile = 0; tile < TileCount; tile++) {
        tiles[tile] = oamAllocateGfx(&oamMain, SpriteSize_32x8, SpriteColorFormat_Bmp);
        if (!tiles[tile]) return false;
        unsigned first = tile == Middle ? 3 : 0, rows = tile == Outer ? 7 : 2;
        for (unsigned i = 0; i < 32*8; i++)
            tiles[tile][i] = i/32-first < rows ? 0x8000 : 0;
    }
    for (int band = 0; band < Bands; band++) {
        for (int i = 0; i < BandSprites; i++) {
            bool bottom = i >= Columns;
            int y = bottom ? 192-8-strips[band].y : strips[band].y;
            // OBJ 0 is the piano cursor.
            oamSet(&oamMain, 1+band*BandSprites+i, i%Columns*32, y, 1, 0,
                   SpriteSize_32x8, SpriteColorFormat_Bmp, tiles[strips[band].tile],
                   -1, false, true, false, bottom != strips[band].flip, false);
        }
    }
    return true;
}

static bool borderVisible;
static void drawBorder(unsigned shade)
{
    static unsigned previous;
    if (previous == shade) return;
    unsigned outer = shade >> 4;
    unsigned inner = shade == 4095 ? 255 : shade >> 5;
    for (int band = 0; band < Bands; band++) {
        // Distances from the PS1 outer edge are 0, 2, 4, ... 12 DS rows.
        unsigned color = outer - ((outer-inner)*band*10 >> 6);
        unsigned alpha = (color*16+127)/255;
        if (alpha) alpha--; // Bitmap OBJ applies (alpha+1)/16, zero is transparent.
        for (int i = 0; i < BandSprites; i++) {
            int id = 1+band*BandSprites+i;
            oamSetAlpha(&oamMain, id, alpha);
            oamSetHidden(&oamMain, id, !alpha);
        }
    }
    previous = shade;
    borderVisible = shade != 0;
}

void lightingFieldScreen(bool active, unsigned shade)
{
    static int backdrop = -1;
    bool changeMask = borderVisible != (shade != 0);
    drawBorder(shade);
    if (active == backdropVisible && !changeMask) return;
    if (!active) {
        if (backdropVisible) bgHide(backdrop);
        backdropVisible = false;
        bgSetPriority(0, 1);
        REG_BLDCNT = shade ? BLEND_DST_BG0 : 0;
        return;
    }
    // WorldEnv adds (level*8+4) in 8-bit space. Transparent margins let
    // a bitmap OBJ blend directly with BG0 without a second blend layer.
    BG_PALETTE[255] = RGB15(brightness, brightness, brightness);
    if (backdrop < 0)
        backdrop = bgInitHidden(2, BgType_Bmp8, BgSize_B8_256x256, 4, 0);
    u16 *pixels = bgGetGfxPtr(backdrop);
    if (!backdropVisible) dmaFillHalfWords(0xffff, pixels, 256*192);
    if (changeMask || (!backdropVisible && shade)) {
        dmaFillHalfWords(shade ? 0 : 0xffff, pixels, 256*BorderHeight);
        dmaFillHalfWords(shade ? 0 : 0xffff, pixels+128*(192-BorderHeight), 256*BorderHeight);
    }
    backdropVisible = true;
    bgSetPriority(0, 2);
    bgSetPriority(backdrop, 1);
    REG_BLDALPHA = 16 | (16 << 8);
    REG_BLDCNT = BLEND_ALPHA | BLEND_SRC_BG2 | BLEND_DST_BG0;
    bgShow(backdrop);
}

void lightingScreen(bool active)
{
    bool update = borderVisible;
    lightingFieldScreen(active, 0);
    if (update) oamUpdate(&oamMain);
}

// A flat field brightness mask can be reproduced from a single row
// while bank A holds the captured frame. Leave captions, inspections
// and the transparent margins of a cinematic border undisturbed.
bool lightingCanCapture(void)
{
    if (REG_DISPCNT & DISPLAY_BG3_ACTIVE) return false;
    return !(REG_DISPCNT & DISPLAY_BG2_ACTIVE) || (backdropVisible && !borderVisible);
}

static struct { bool active; uint8_t bank; int16_t stride; } capture;

void lightingCaptureBegin(void)
{
    if (!(REG_DISPCNT & DISPLAY_BG2_ACTIVE)) return;
    capture.active = true;
    capture.bank = VRAM_G_CR;
    capture.stride = REG_BG2PD;
    // BG2 uses bitmap base 4. Bank A has already moved to LCD mode.
    vramSetBankG(VRAM_G_MAIN_BG_0x06010000);
    dmaFillHalfWords(0xffff, bgGetGfxPtr(2), 256);
    REG_BG2PD = 0;
}

void lightingCaptureEnd(void)
{
    if (capture.active) {
        VRAM_G_CR = capture.bank;
        REG_BG2PD = capture.stride;
    }
    vramSetBankA(VRAM_A_MAIN_BG);
    if (!capture.active) return;
    // The 96 KiB capture overwrote the first 32 KiB of the BG2 mask.
    dmaFillHalfWords(0xffff, bgGetGfxPtr(2), 32*1024);
    capture.active = false;
}

static int interpolate(int from, int to, int weight)
{
    return from + (to-from)*weight/FullBeam;
}

static unsigned component(unsigned level)
{
    return level < 31 ? level : 31;
}

// PS1 modulation can double a texel. The DS can only attenuate it.
// Give the spot-lit room palette headroom at load time, keeping a
// shoulder for bright texels so pale surfaces retain their detail.
static unsigned expandChannel(unsigned value)
{
    if (!value) return 0;
    return value <= 10 ? 2*value-1 : 19 + ((value-10)*12+10)/21;
}

void lightingScenePalette(uint16_t *palette, unsigned count)
{
    if (on->light != LightSpot || !(on->flags & EnvFlashlight)) return;
    for (unsigned i = 0; i < count; i++) {
        unsigned c = palette[i];
        palette[i] = RGB15(expandChannel(c & 31), expandChannel(c >> 5 & 31),
                           expandChannel(c >> 10 & 31));
    }
    expanded = true;
    invalidate();
}

uint16_t lightingRainColor(unsigned depth, unsigned splash)
{
    // Particle_RainDraw uses preset 10's fixed warm tint for the match.
    // Otherwise func_80055A50 attenuates the grey streak by the fog ramp.
    bool match = on->id == PresetLighter && blendLevel();
    if (splash) {
        int intensity = 128-8*splash;
        intensity -= (intensity*splash)>>4;
        int grey = intensity>>2;
        return RGB15((intensity+(match ? 10 : 0))>>2,grey,grey);
    }
    if (match) return RGB15(9,4,4);
    int level = interpolate(off->rain[0], on->rain[0], blendLevel());
    unsigned distance = interpolate(off->distance,on->distance,blendLevel()) >> 4;
    if (fog) level -= environmentFogDensity(distance,depth)>>4;
    int value = level > 0 ? component(level>>1) : 0;
    return RGB15(value,value,value);
}

uint16_t lightingInsectColor(void)
{
    // func_800CD8E8 modulates the opaque strip with g_WorldEnv_SnowColor.
    unsigned rgb[3];
    for (unsigned i = 0; i < 3; i++)
        rgb[i] = component(interpolate(off->snow[i], on->snow[i], blendLevel()) >> 2);
    return RGB15(rgb[0], rgb[1], rgb[2]);
}

uint16_t lightingSnowColor(void)
{
    // PS1 semi-transparent, additive snow over the field backdrop.
    unsigned rgb[3];
    for (unsigned i = 0; i < 3; i++)
        rgb[i] = component(clearColor[i] + (interpolate(off->snow[i], on->snow[i], blendLevel()) >> 2));
    return RGB15(rgb[0], rgb[1], rgb[2]);
}

unsigned lightingFlarePower(void)
{
    if (lightMode != LightSpot || pointLight >= 0) return 0;
    return interpolate(off->flags & EnvLensFlare ? 256 : 0, on->flags & EnvLensFlare ? 256 : 0, blendLevel());
}

static unsigned sceneComponent(unsigned product)
{
    return product < 1024 ? 0 : component((product >> 10)-1);
}

static void updateEnvironment(unsigned roadLight)
{
    int beam = blendLevel();
    const EnvironmentPreset *a = off, *b = on;
    // WorldEnv_Update uses preset 8 for one frame in darkness.
    bool dark = lightingDark();
    if (flash && dark) a = b = environmentPreset(PresetFlash);
    lightMode = beam ? b->light : a->light;
    intensity = interpolate(a->spot, b->spot, beam);
    if (flash && !dark) intensity += 1228;
    ambient = interpolate(a->ambient, b->ambient, beam) >> 5;
    levelLimit = interpolate(a->limit, b->limit, beam);
    unsigned tint[3];
    for (unsigned i = 0; i < 3; i++) {
        tint[i] = interpolate(a->tint[i], b->tint[i], beam) >> 5;
        clearColor[i] = interpolate(a->color[i], b->color[i], beam) >> 3;
    }
    for (int i = 0; i < 256; i++) {
        unsigned level = i < levelLimit ? i : levelLimit;
        shading[i] = RGB15(component((tint[0]*level+256)>>9), component((tint[1]*level+256)>>9),
                           component((tint[2]*level+256)>>9));
        // Account for the DS modulator's +1 on each operand before rounding.
        scenery[i] = expanded ? RGB15(sceneComponent(tint[0]*level), sceneComponent(tint[1]*level),
                                      sceneComponent(tint[2]*level)) : shading[i];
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
        // At shift 9 each W-buffer entry spans half a metre. Widen the step for
        // longer transition distances so the complete ramp fits 32 entries.
        unsigned shift = 9, step = 128;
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
    int beam = blendLevel();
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
    glClearFogEnable(fog && !blackBackdrop);
    if (fog) glEnable(GL_FOG);
    else glDisable(GL_FOG);
    return fog ? POLY_FOG : 0;
}

static uint16_t lightColor(int level)
{
    return shading[level < 0 ? 0 : level < 255 ? level : 255];
}

uint16_t lightingAmbientColor(void) { return lightColor(ambient); }

static inline int screenCue(int dot, unsigned perspective)
{
    if (dot <= 0) return 0;
    int cue = (dot * (int)perspective) >> 16;
    return cue < 2047 ? cue : 2047;
}

static inline unsigned lightProjection(unsigned square)
{
    unsigned depth = square >> 12;
    unsigned shift = depth >= 512 ? 23-__builtin_clz(depth) : 0;
    return projection[depth >> shift] >> shift;
}

// Adapt func_8005A478's spotlight projection and ambient/direct split to
// one sample per actor. The mesh batches carry no per-corner normals.
uint16_t lightingActorColor(const Flashlight *lamp, int x, int y, int z, int yaw)
{
    if (lightMode == LightNone) return lightingAmbientColor();
    int sx = sinLerp(yaw*8), sz = cosLerp(yaw*8);
    if (lightMode == LightDirectional) {
        int dot = -(sx*direction[0] + sz*direction[2]) >> 12;
        return lightColor(ambient + (dot > 0 ? dot >> 6 : 0));
    }
    int source, dot;
    if (pointLight >= 0) {
        source = pointLight;
        x -= pointOrigin[0];
        y -= pointOrigin[1];
        z -= pointOrigin[2];
    } else {
        if (!lamp) return lightingAmbientColor();
        source = intensity;
        x -= lamp->x;
        y -= lamp->y;
        z -= lamp->z;
    }
    // Ignore unlit distant actors before squaring large world offsets.
    if (x < -10240 || x > 10240 || y < -10240 || y > 10240 || z < -10240 || z > 10240)
        return lightingAmbientColor();
    unsigned square = x*x+y*y+z*z;
    int distance = sqrt32(square);
    if (!distance) distance = 1;
    unsigned perspective = lightProjection(square);
    dot = pointLight >= 0 ? y : (lamp->dx*x + lamp->dy*y + lamp->dz*z) >> 12;
    int along = screenCue((dot*source) >> 12, perspective);
    int depthCue = (perspective * (source >> 8)) >> 12;
    int radial = screenCue(distance, perspective);
    int highlight = ((radial*(along+(depthCue >> 4))) >> 5)-16;
    int spill = (along >> 1)+(depthCue >> 2);
    int level = ((highlight > 0 ? highlight : 0) + (spill < 48 ? spill : 48)) >> 1;
    if (level > levelLimit) level = levelLimit;
    int indirect = level >> 2;
    if (indirect > 40) indirect = 40;
    // Average the illuminated side of the body, retaining fill on the
    // opposite side. A near-field source covers both sides of the actor.
    int facing = -(sx*x + sz*z) / distance;
    if (facing > 4096) facing = 4096;
    if (facing < -4096) facing = -4096;
    int weight = 2560 + (facing*1536 >> 12);
    if (distance < 256) weight += (4096-weight)*(256-distance) >> 8;
    int direct = (level-indirect)*weight >> 12;
    return lightColor(ambient + indirect + direct);
}

static inline uint16_t vertexColor(const LitPoint *v, const Flashlight *lamp,
                                   unsigned positionShift, const uint16_t *table)
{
    int x = (v->x >> positionShift)-lamp->x;
    int y = -(v->y >> positionShift)-lamp->y;
    int z = -(v->z >> positionShift)-lamp->z;
    unsigned perspective = lightProjection(x*x+y*y+z*z);
    int along = screenCue((lamp->dx*x + lamp->dy*y + lamp->dz*z) >> 12, perspective);
    int facing = screenCue((v->nx*x + v->ny*y + v->nz*z) >> 7, perspective);
    int depthCue = (perspective * (intensity >> 8)) >> 12;
    int highlight = ((facing*(along+(depthCue >> 4))) >> 5)-16;
    int spill = (along >> 1)+(depthCue >> 2);
    int light = ambient + (highlight > 0 ? highlight : 0) + (spill < 48 ? spill : 48);
    return table[light < 255 ? light : 255];
}

static void unrotate(int p[3], int d[3], unsigned axis, int angle)
{
    unsigned a = axis == PropZ ? 0 : axis+1;
    unsigned b = a == 2 ? 0 : a+1;
    int c = cosLerp(angle), s = sinLerp(angle);
    int x = p[a], y = p[b];
    p[a] = (c*x+s*y) >> 12;
    p[b] = (c*y-s*x) >> 12;
    x = d[a];
    y = d[b];
    d[a] = (c*x+s*y) >> 12;
    d[b] = (c*y-s*x) >> 12;
}

// Apply the inverse of the hardware model transform to the source once
// per prop. Light positions and normals use the PS1 basis (+Y down, +Z
// forward). The hardware vertex basis negates Y and Z.
static void localLight(Flashlight *source, unsigned positionShift, const PropPose *pose)
{
    int p[3] = {source->x, -source->y, -source->z};
    int d[3] = {source->dx, -source->dy, -source->dz};
    for (int i = 0; i < 3; i++)
        p[i] -= (pose->pivot[i]+pose->shift[i]) >> positionShift;
    if (pose->yaw) unrotate(p,d,PropY,pose->yaw);
    if (pose->pitch) unrotate(p,d,PropX,pose->pitch);
    if (pose->angle) unrotate(p,d,pose->axis,pose->angle);
    for (int i = 0; i < 3; i++) p[i] += pose->pivot[i] >> positionShift;
    *source = (Flashlight){p[0],-p[1],-p[2],d[0],-d[1],-d[2]};
}

static ARM_CODE void shade(const LitPoint *points, uint16_t *colors, unsigned count,
                           const Flashlight *lamp, unsigned positionShift, const PropPose *pose,
                           const uint16_t *table)
{
    Flashlight source = *lamp;
    if (pointLight >= 0)
        source = (Flashlight){.x=pointOrigin[0], .y=pointOrigin[1], .z=pointOrigin[2]};
    else if (lightMode == LightDirectional)
        source = (Flashlight){.dx=direction[0], .dy=direction[1], .dz=direction[2]};
    if (pose) localLight(&source, positionShift, pose);
    if (pointLight >= 0) {
        for (unsigned i = 0; i < count; i++) {
            const LitPoint *p = &points[i];
            int dx = (p->x >> positionShift)-source.x;
            int dy = -(p->y >> positionShift)-source.y;
            int dz = -(p->z >> positionShift)-source.z;
            unsigned distance = dx*dx+dy*dy+dz*dz;
            unsigned light = ((unsigned)pointLight/128)*32768/(32768+distance/12);
            light = ambient + light*4;
            colors[i] = lightColor(light);
        }
        return;
    }
    if (lightMode == LightDirectional && intensity) {
        for (unsigned i = 0; i < count; i++) {
            const LitPoint *p = &points[i];
            int dot = (p->nx*source.dx + p->ny*source.dy + p->nz*source.dz) >> 12;
            int light = ambient + (dot > 0 ? dot : 0);
            colors[i] = lightColor(light);
        }
    } else if (intensity) {
        // WorldEnvRender_LightTransform scales the direction by intensity.
        Flashlight scaled = source;
        scaled.dx = scaled.dx*intensity >> 12;
        scaled.dy = scaled.dy*intensity >> 12;
        scaled.dz = scaled.dz*intensity >> 12;
        for (unsigned i = 0; i < count; i++) colors[i] = vertexColor(&points[i], &scaled, positionShift, table);
    } else {
        uint16_t color = table[ambient < 255 ? ambient : 255];
        for (unsigned i = 0; i < count; i++) colors[i] = color;
    }
}

// Only the stationary room geometry can reuse the previous light pass.
void lightingShade(const LitPoint *points, uint16_t *colors, unsigned count,
                   const Flashlight *lamp, unsigned positionShift)
{
    int beam = blendLevel();
    if (pointLight >= 0) {
        if (shadedPoint == pointLight) return;
        shadedPoint = pointLight;
        shadedBeam = -1;
    } else {
        if (shadedBeam == beam && (lightMode != LightSpot || !memcmp(&shadedLamp, lamp, sizeof *lamp)))
            return;
        shadedBeam = beam;
        shadedLamp = *lamp;
        shadedPoint = -1;
    }
    shade(points, colors, count, lamp, positionShift, NULL, scenery);
}

void lightingShadeProp(const LitPoint *points, uint16_t *colors, unsigned count,
                       const Flashlight *lamp, unsigned positionShift, const PropPose *pose,
                       bool itemPalette)
{
    shade(points, colors, count, lamp, positionShift, pose, itemPalette ? shading : scenery);
}
