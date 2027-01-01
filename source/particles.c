// SPDX-License-Identifier: GPL-3.0-only
// Adapted from the USA 1.1 Particle_SnowInitialize, Particle_MovementUpdate
// and Particle_SnowDraw routines. Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "lighting.h"
#include "particles.h"
#include "player.h"
#include "fixed_angle.h"
#include "rain.h"
#include "swarm.h"
#include "vram_layout.h"

enum { MaxSnow = 300, Metre = 4096 };
typedef struct {
    int16_t x, z, dx, dz;
    uint16_t height, speed;
    uint8_t rest;
} Flake;
typedef struct {
    int16_t x, z;
    uint8_t offset, period, tile;
} Smoke;
// Snow and scripted smoke occupy disjoint rooms. Fire is procedural.
enum { MaxSmoke = 150 };
static union {
    union { Flake flake; Raindrop drop; } weather[MaxSnow];
    Smoke smoke[MaxSmoke];
} pool;
static bool smokeReady;
static Rain rain;
static RainView rainView;
static ActorTextureRegion weatherTexture;
static MapOverlay particleOverlay;
static struct {
    uint32_t seed;
    unsigned count, tick;
    int x, z, radius, height;
    int west, east, south, north;
    bool anchored;
} snow;

// env_effects.c, func_8005F6B0, func_80060044 and func_8006342C.
// Reserve the first slot for the flash even when all other slots are occupied.
enum { MaxEffects = 32, WideFlash = 0xcc/2, NarrowFlash = 0xa3/2 };
typedef enum { Blood, Dust, SmokeTrail, Flash } EffectKind;
typedef struct {
    CombatPoint point;
    int16_t dx, dy, dz;
    uint8_t age, life, kind, tile, size, angle;
} Effect;
static Effect combatEffects[MaxEffects];
static unsigned activeEffects;
static int flareRate;
static uint32_t effectSeed;
static BloodColor bloodColor;

void particlesBloodColor(BloodColor color) { bloodColor = color; }

static unsigned effectRandom(void)
{
    effectSeed = effectSeed*1664525u+1013904223u;
    return effectSeed>>16;
}

static Effect *emit(EffectKind kind, CombatPoint point, unsigned life)
{
    unsigned slot = 0;
    if (kind != Flash) {
        for (slot = 1; slot < MaxEffects && combatEffects[slot].life; slot++) {}
        if (slot == MaxEffects) return NULL;
    }
    Effect *p = &combatEffects[slot];
    if (!p->life) activeEffects++;
    *p = (Effect){.point=point, .life=life, .kind=kind, .angle=effectRandom()>>8};
    return p;
}

void particlesBlood(CombatPoint hit, unsigned strength)
{
    if (strength > 3) strength = 3;
    for (unsigned i = 0; i < strength; i++) {
        Effect *p = emit(Blood, hit, 77);
        if (!p) return;
        p->point.x += (int)(effectRandom()>>7)-255;
        p->point.y += (int)(effectRandom()>>7)-255;
        p->point.z += (int)(effectRandom()>>7)-255;
        p->tile = effectRandom()%3;
        p->size = 6*strength;
        p->age = effectRandom()>>14;
    }
}

static void plume(CombatPoint point, unsigned count, EffectKind kind)
{
    for (unsigned i = 0; i < count; i++) {
        Effect *p = emit(kind, point, 22+(effectRandom()>>14));
        if (!p) return;
        p->tile = effectRandom()%3;
        p->dx = (int)(effectRandom()>>10)-32;
        p->dz = (int)(effectRandom()>>10)-32;
        p->dy = -12-(int)(effectRandom()>>10);
    }
}

void particlesImpact(CombatPoint hit) { plume(hit, 3, Dust); }

void particlesFlash(CombatPoint origin, int yaw, bool shotgun)
{
    Effect *p = emit(Flash, origin, 4);
    p->size = shotgun ? WideFlash : NarrowFlash;
    p->angle = yaw>>4;
    p->tile = effectRandom()>>8;
    plume(origin, shotgun ? 5 : 3, SmokeTrail);
}

static bool advanceEffects(void)
{
    if (!activeEffects) return false;
    for (unsigned i = 0; i < MaxEffects; i++) {
        Effect *p = &combatEffects[i];
        if (!p->life) continue;
        if (++p->age >= p->life) {
            p->life = 0;
            activeEffects--;
        } else {
            p->point.x += p->dx;
            p->point.y += p->dy;
            p->point.z += p->dz;
        }
    }
    return true;
}

static unsigned random16(void)
{
    snow.seed = snow.seed*1664525u + 1013904223u;
    return snow.seed >> 16;
}

static int spread(int radius)
{
    // Two uniform draws in [0,radius). Multiplication avoids ARM9 division.
    return (int)((random16()*radius)>>16) + (int)((random16()*radius)>>16) - radius;
}

static void scatter(Flake *p)
{
    p->x = spread(snow.radius);
    p->z = spread(snow.radius-abs(p->x));
}

static void spawn(Flake *p)
{
    *p = (Flake){.height = snow.height, .speed = 100};
    scatter(p);
}

static struct {
    Swarm swarm;
    unsigned tick, fraction;
    bool enabled, visible;
} bugs;

bool particlesLoadWeather(FILE *file, unsigned slot)
{
    uint32_t palettes[80], pixels[320];
    bugs.enabled = bugs.visible = false;
    if (fread(bugs.swarm.centers, sizeof bugs.swarm.centers, 1, file) != 1 ||
        fread(palettes, 64, 1, file) != 1 || fread(pixels, 1024, 1, file) != 1 ||
        fread(palettes+16, 256, 1, file) != 1 || fread(pixels+256, 256, 1, file) != 1 ||
        !uploadEnemyTexture(slot, pixels, sizeof pixels, palettes, sizeof palettes, &weatherTexture))
        return false;
    swarmStart(&bugs.swarm);
    bugs.tick = bugs.fraction = 0;
    bugs.enabled = true;
    return true;
}

void particlesStartRain(void)
{
    rain = (Rain){.active=true, .seed=snow.seed};
    snow.tick = 0;
}

void particlesEnter(const RoomEnvironment *env, const SnowRegion *region)
{
    // The same map can span several room loads while a weather change
    // is in progress. Combat effects are still local to each room.
    bool keepWeather = env->overlay == particleOverlay && rain.active;
    if (env->overlay != particleOverlay) bugs.enabled = bugs.visible = false;
    particleOverlay = env->overlay;
    memset(combatEffects, 0, sizeof combatEffects);
    activeEffects = 0;
    flareRate = 0;
    effectSeed = env->overlay;
    smokeReady = false;
    if (keepWeather) return;
    rain = (Rain){0};
    memset(&snow, 0, sizeof snow);
    if (!env->weather || !region->radius) return;
    snow.count = env->weather == 1 ? MaxSnow/2 : MaxSnow;
    snow.seed = env->overlay;
    snow.radius = region->radius*Metre;
    snow.height = region->height*Metre;
    snow.west = region->west*Metre/10;
    snow.east = region->east*Metre/10;
    snow.south = region->south*Metre/10;
    snow.north = region->north*Metre/10;
    for (unsigned i = 0; i < snow.count; i++) {
        Flake *p = &pool.weather[i].flake;
        spawn(p);
        // Approximate the 150-step warm start in a single pass.
        int age = random16()*150 >> 16;
        int fall = age*(200+age);
        p->height = fall < snow.height ? snow.height-fall : 0;
        p->speed += age;
        p->dx = spread(48);
        p->dz = spread(48);
        if (!p->height) p->rest = 1+(random16()>>11);
    }
}

static void move(Flake *p, int dx, int dz, bool cut)
{
    int x = p->x+dx, z = p->z+dz;
    if (abs(x)+abs(z) > snow.radius) {
        if (cut || abs(x)+abs(z) > snow.radius+1024) {
            scatter(p);
            return;
        }
        x = -x;
        z = -z;
    }
    p->x = x;
    p->z = z;
}

void particlesCamera(const CameraPose *view)
{
    if (!snow.count && !rain.active) return;
    int dx = (view->watchX-view->x)/16, dz = (view->watchZ-view->z)/16;
    int length = sqrt32(dx*dx+dz*dz);
    int x = view->x + (length ? dx*3*Metre/length : 0);
    int z = view->z + (length ? dz*3*Metre/length : 0);
    if (snow.anchored && (snow.x != x || snow.z != z)) {
        int mx = snow.x-x, mz = snow.z-z;
        bool cut = abs(mx)>10000 || abs(mz)>10000 || mx*mx+mz*mz > 10000*10000;
        for (unsigned i = 0; i < snow.count; i++) move(&pool.weather[i].flake, mx, mz, cut);
    }
    if (rain.active) rainView = (RainView){x,z,view->x,view->z,fixedAngle(dx,dz)};
    snow.x = x;
    snow.z = z;
    snow.anchored = true;
}

ParticleUpdate particlesTick(int playerX, int playerZ)
{
    bool changed = advanceEffects();
    if (bugs.enabled && !(++bugs.tick & 1)) {
        bool visible = swarmNear(&bugs.swarm,playerX,playerZ);
        changed |= visible || bugs.visible;
        bugs.visible = visible;
        if (visible) {
            CameraVector hand;
            bugs.fraction += 33366*4096;
            swarmStep(&bugs.swarm,bugs.fraction/1000000,playerX,playerZ,
                      playerMatchHandQ8(&hand) ? &hand : NULL);
            bugs.fraction %= 1000000;
        }
    }
    if ((!snow.count && !rain.active) || (++snow.tick & 1))
        return changed ? EffectsChanged : ParticlesStill;
    if (rain.active && snow.anchored) {
        unsigned first = snow.count, end = first+rain.count;
        RainStep step;
        snow.count = rainAdvance(&rain,rainView,&step);
        for (unsigned i = snow.count; i < snow.count+rain.count; i++) {
            Raindrop *p = &pool.weather[i].drop;
            if (i < first || i >= end) p->state = 0;
            rainUpdate(&rain,&step,p);
        }
    }
    for (unsigned i = 0; i < snow.count; i++) {
        Flake *p = &pool.weather[i].flake;
        if (p->rest) {
            if (++p->rest >= 31) spawn(p);
            continue;
        }
        unsigned r = random16();
        p->dx += (int)((r*15)>>16)-7;
        r = random16();
        p->dz += (int)((r*15)>>16)-7;
        p->speed += (int)((r*5)>>16)-1;
        move(p, 4*p->dx, 4*p->dz, false);
        int fall = (p->speed>>1)*4;
        if (p->height > fall) p->height -= fall;
        else if (snow.height > 6*Metre) spawn(p);
        else {
            p->height = 0;
            p->rest = 2;
        }
    }
    return changed ? EffectsChanged : WeatherChanged;
}

static void reflect(int *x, int *z)
{
    if ((snow.west && *x <= snow.west) || (snow.east && *x >= snow.east) ||
        (snow.south && *z <= snow.south) || (snow.north && *z >= snow.north)) return;
    if (snow.west) *x = 2*snow.west-*x;
    else if (snow.east) *x = 2*snow.east-*x;
    else if (snow.south) *z = 2*snow.south-*z;
    else if (snow.north) *z = 2*snow.north-*z;
}

static int transform(const int *row, int x, int y, int z)
{
    return row[12] + ((row[0]*x + row[4]*y + row[8]*z)>>12);
}

static unsigned particleBudget(unsigned requested, int sides)
{
    // Leave headroom for commands still in the geometry FIFO.
    int available = (6144-384-(int)GFX_VERTEX_RAM_USAGE)/sides;
    int polygons = 2048-128-(int)GFX_POLYGON_RAM_USAGE;
    if (available > polygons) available = polygons;
    if (available <= 0) return 0;
    return (unsigned)available < requested ? (unsigned)available : requested;
}

void particlesDrawFire(int fireClock, int light, unsigned texture, unsigned palette)
{
    if (!light) return;
    // Preserve the original flame tiles and hue changes. Use fewer
    // translucent billboards for the DSi polygon and blend buffers.
    unsigned count = particleBudget(40, 4);
    GFX_TEX_FORMAT = texture;
    GFX_PAL_FORMAT = 2*palette;
    for (unsigned i = 0; i < count; i++) {
        unsigned seed = i*2654435761u;
        unsigned life = (fireClock*31 + (seed >> 17)) & 4095;
        int radius = 280 - (int)life/24;
        int x = -308 + (cosLerp(seed >> 17)*radius >> 12);
        int y = 420 + (int)life*11/24;
        int z = -922 + (sinLerp(seed >> 17)*radius >> 13);
        int half = 180 + (seed >> 24)/2 + life/24;
        int alpha = (4096-(int)life)*light/(4096*270);
        if (alpha < 1) continue;
        if (alpha > 28) alpha = 28;
        int u = (i & 1) ? 64 : 0, v = (i & 2) ? 64 : 0;
        glColor(RGB15(31, 30-life/256, 20-life/256));
        glPolyFmt(POLY_ALPHA(alpha) | POLY_ID(i+1) | POLY_CULL_NONE);
        glBegin(GL_QUADS);
        glTexCoord2t16(u*16, (v+63)*16); glVertex3v16(x-half, y-half, z);
        glTexCoord2t16((u+63)*16, (v+63)*16); glVertex3v16(x+half, y-half, z);
        glTexCoord2t16((u+63)*16, v*16); glVertex3v16(x+half, y+half, z);
        glTexCoord2t16(u*16, v*16); glVertex3v16(x-half, y+half, z);
        glEnd();
    }
}

void particlesStartSmoke(void)
{
    if (snow.count || rain.active) return;
    smokeReady = true;
    uint32_t random = 1;
    for (unsigned i = 0; i < MaxSmoke; i++) {
        random = random*1664525u+1013904223u;
        unsigned angle = (random >> 16) & 32767, radius = (random >> 4) % 369;
        unsigned period = 65+(random >> 26)%22;
        pool.smoke[i] = (Smoke){(int)radius*cosLerp(angle)/4096, (int)radius*sinLerp(angle)/4096,
                                i*period/MaxSmoke, period, (random >> 24)%3};
    }
}

void particlesDrawSmoke(unsigned elapsed, unsigned texture, unsigned palette)
{
    if (!smokeReady) return;
    unsigned count = particleBudget(MaxSmoke, 4);
    GFX_TEX_FORMAT = texture | (TEXTURE_SIZE_32 << 20) | (TEXTURE_SIZE_128 << 23) | (GL_RGB32_A3 << 26);
    GFX_PAL_FORMAT = palette;
    glColor(RGB15(31,31,31));
    for (unsigned i = 0; i < count; i++) {
        const Smoke *p = &pool.smoke[i];
        unsigned t = elapsed+p->offset;
        // The original sustains the cloud for three seconds, then lets it dissipate.
        if (elapsed >= 180 && t/p->period != (180u+p->offset)/p->period) continue;
        t %= p->period;
        unsigned alpha = 13*(p->period-t)/p->period;
        if (!alpha) continue;
        int half = t < 10 ? 128+13*t : 256;
        // Billboard basis for the authored cutscene camera in DS world axes.
        int rx = (half*3930)>>12, rz = (half*1171)>>12;
        int ux = -(half*549)>>12, uy = (half*3610)>>12, uz = (half*1840)>>12;
        int x = (3277+p->x*(int)(128+t)/128)/2;
        int z = (2048+p->z*(int)(128+t)/128)/2;
        int y = 2048+14*t, v = p->tile*32;
        glPolyFmt(POLY_ALPHA(alpha) | POLY_ID(1+i%62) | POLY_CULL_NONE);
        glBegin(GL_QUADS);
        glTexCoord2t16(0, v<<4);
        glVertex3v16(x-rx+ux, y+uy, z-rz+uz);
        glTexCoord2t16(31<<4, v<<4);
        glVertex3v16(x+rx+ux, y+uy, z+rz+uz);
        glTexCoord2t16(31<<4, (v+31)<<4);
        glVertex3v16(x+rx-ux, y-uy, z+rz-uz);
        glTexCoord2t16(0, (v+31)<<4);
        glVertex3v16(x-rx-ux, y-uy, z-rz-uz);
        glEnd();
    }
}

static unsigned bloodTint(void)
{
    // Approximate the subtractive CLUTs selected by func_8005F55C.
    switch (bloodColor) {
    case BloodGreen: return RGB15(2,15,2);
    case BloodViolet: return RGB15(12,2,17);
    case BloodBlack: return 0;
    default: return RGB15(15,1,1);
    }
}

void particlesPoolTick(BloodPool *pool, int dt)
{
    bloodAdvance(pool,dt,rain.active);
}

// func_80062708 splits a flat stain into 16 quads for PS1 affine
// interpolation. The DS interpolates perspective UVs across one quad.
// Use the nearest scene layer's W bias without moving the corners.
void particlesDrawPool(const BloodPool *pool, RoomOrigin origin, unsigned fog, unsigned color)
{
    unsigned offset = bloodTextureOffset();
    if (!offset) return;
    const CameraPose *view = playerView();
    unsigned tint = bloodTint();
    glColor(RGB15(((tint&31)*(color&31))>>5, (((tint>>5)&31)*((color>>5)&31))>>5,
                  ((tint>>10)*(color>>10))>>5));
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glScalef32(4064,4064,4064);
    glMatrixMode(GL_MODELVIEW);
    GFX_TEX_FORMAT = (offset>>3) | (TEXTURE_SIZE_32<<20) | (TEXTURE_SIZE_128<<23) | (GL_RGB32_A3<<26);
    GFX_PAL_FORMAT = 2*EffectFirstPalette;
    for (unsigned i=0; i<pool->count; i++) {
        const BloodSpot *p = &pool->spots[i];
        if (p->extent<2 || abs(view->x-p->point.x)+abs(view->z-p->point.z)>20*4096) continue;
        int x = ((p->point.x-origin.x)>>4)-p->extent;
        int z = ((p->point.z-origin.z)>>4)-p->extent;
        int size = (p->extent>>1)*4, y = -(p->point.y>>4)*8;
        glPushMatrix();
        glTranslatef32(x*8,y,-z*8);
        int v = p->tile*32;
        int density = p->age>5*4096 ? 160-((p->age-5*4096)>>10) : 160;
        if (density<32) density=32;
        glPolyFmt(POLY_ALPHA(31*density/160) | POLY_ID(1+i) | POLY_CULL_NONE | fog);
        glBegin(GL_QUADS);
        glTexCoord2t16(0,v*16);           glVertex3v16(0,0,0);
        glTexCoord2t16(31*16,v*16);       glVertex3v16(size*8,0,0);
        glTexCoord2t16(31*16,(v+31)*16);  glVertex3v16(size*8,0,-size*8);
        glTexCoord2t16(0,(v+31)*16);      glVertex3v16(0,0,-size*8);
        glEnd();
        glPopMatrix(1);
    }
    glMatrixMode(GL_PROJECTION);
    glPopMatrix(1);
    glMatrixMode(GL_MODELVIEW);
}

// func_80063A50 spreads six textured strips around the firing direction.
// The offsets are Q12 metres. One DS scene unit spans two metres.
static void drawFlash(const Effect *p, RoomOrigin origin, unsigned count)
{
    bool shotgun = p->size == WideFlash;
    int length = (shotgun ? 0x28f : 0x333)/2;
    glPushMatrix();
    glTranslatef32((p->point.x-origin.x)/2, -p->point.y/2, (origin.z-p->point.z)/2);
    glRotateYi(-p->angle*128);
    glColor(RGB15(31,30,20));
    for (unsigned i=0; i<count; i++) {
        glPushMatrix();
        glRotateZi((p->tile*32 + i*32768/6) & 32767);
        glRotateXi(shotgun ? 0x180*8 : 0x100*8);
        glPolyFmt(POLY_ALPHA(25) | POLY_ID(1+i) | POLY_CULL_NONE);
        glBegin(GL_QUADS);
        glTexCoord2t16(96*16,128*16); glVertex3v16(-p->size,0,-length);
        glTexCoord2t16(127*16,128*16); glVertex3v16(p->size,0,-length);
        glTexCoord2t16(127*16,159*16); glVertex3v16(p->size,0,0);
        glTexCoord2t16(96*16,159*16); glVertex3v16(-p->size,0,0);
        glEnd();
        glPopMatrix(1);
    }
    glPopMatrix(1);
}

static void drawEffects(const int *clip, RoomOrigin origin, int scaleX, int scaleY, int near)
{
    unsigned flash = combatEffects[0].life ? 6 : 0;
    unsigned available = particleBudget(activeEffects+(flash ? 5 : 0), 4);
    if (flash) {
        if (flash > available) flash = available;
        drawFlash(&combatEffects[0],origin,flash);
        available -= flash;
    }
    glLoadIdentity();
    for (unsigned i = 1; i < MaxEffects && available; i++) {
        const Effect *p = &combatEffects[i];
        if (!p->life) continue;
        int x = (p->point.x-origin.x)/2, y = -p->point.y/2, z = (origin.z-p->point.z)/2;
        int w = transform(clip+3,x,y,z);
        if (w <= near || w >= 32768) continue;
        int cx = transform(clip,x,y,z), cy = transform(clip+1,x,y,z);
        if (abs(cx)>w || abs(cy)>w) continue;
        int px = cx*scaleX>>12, py = cy*scaleY>>12;
        int u = 96, v = 128, half, alpha;
        if (p->kind == Blood) {
            unsigned frame = p->age*68/327;
            u = p->tile*32;
            v = (frame > 7 ? 7 : frame)*32;
            half = 8*(3*p->size+2*frame);
            alpha = 31-30*p->age/p->life;
            glColor(bloodTint());
        } else {
            v = 160+p->tile*32;
            half = 90+14*p->age;
            alpha = (p->kind == Dust ? 17 : 11)*(p->life-p->age)/p->life;
            if (!alpha) continue;
            glColor(p->kind == Dust ? RGB15(23,19,15) : RGB15(28,28,30));
        }
        // Bring the sprite slightly forward from the hit surface.
        w = w > near+256 ? w-256 : near+1;
        int a = half*cosLerp(p->angle*128)>>12, b = half*sinLerp(p->angle*128)>>12;
        glPolyFmt(POLY_ALPHA(alpha) | POLY_ID(6+i) | POLY_CULL_NONE);
        glBegin(GL_QUADS);
        glTexCoord2t16(u*16,v*16);           glVertex3v16(px-a-b,py-b+a,-w);
        glTexCoord2t16((u+31)*16,v*16);      glVertex3v16(px+a-b,py+b+a,-w);
        glTexCoord2t16((u+31)*16,(v+31)*16); glVertex3v16(px+a+b,py+b-a,-w);
        glTexCoord2t16(u*16,(v+31)*16);      glVertex3v16(px-a+b,py-b-a,-w);
        glEnd();
        available--;
    }
}

// Reuse the room clip matrix to reject offscreen particles before
// submission. Eye-space triangles retain W depth and constant pixel sizes.
// shLensFlareMakeEffectTargetRate and vwOresenHokan (USA 1.1).
// Use the original uniformly spaced angle and depth intervals in Q12 and Q8.
static int flareCurve(const int16_t values[7], int x, int start, int width)
{
    if (x <= start) return values[0];
    if (x >= start+6*width) return values[6];
    unsigned i = (x-start)/width;
    int t = (x-start)%width;
    return (values[i]*(width-t) + values[i+1]*t)/width;
}

static int flareTarget(int angle, int depth, int power)
{
    static const int16_t gain[] = {614, 819, 1024, 1228, 1433, 2048, 5324};
    static const int16_t falloff[] = {16384, 5324, 3686, 2867, 2048, 1433, 819};
    int intensity = power*flareCurve(falloff, depth, 204, (3328-204)/6)>>8;
    int target = intensity*flareCurve(gain, angle, 75*4096/360, (167-75)*4096/360/6)>>12;
    return target > 6144 ? 6144 : target;
}

static void flareQuad(int x, int y, int w, int radius, int tile, int alpha, int id)
{
    if (alpha < 1 || radius < 1 || abs(x)+radius > 32767 || abs(y)+radius > 32767) return;
    int v = tile*32;
    glPolyFmt(POLY_ALPHA(alpha > 31 ? 31 : alpha) | POLY_ID(id) | POLY_CULL_NONE);
    glBegin(GL_QUADS);
    glTexCoord2t16(96*16,v*16);       glVertex3v16(x-radius,y+radius,-w);
    glTexCoord2t16(127*16,v*16);      glVertex3v16(x+radius,y+radius,-w);
    glTexCoord2t16(127*16,(v+31)*16); glVertex3v16(x+radius,y-radius,-w);
    glTexCoord2t16(96*16,(v+31)*16);  glVertex3v16(x-radius,y-radius,-w);
    glEnd();
}

// shLensFlareEffect_Draw rotates the BG_ETC diamond about the projected
// lamp. The mask follows its original screen coordinates, before depth bias.
static void flareStreaks(int x, int y, int w, int unit, int rate, int xy, int tilt,
                         int screenSum, int depth, unsigned count)
{
    static const int16_t degrees[] = {
        -175,-168,-130,-115,-60,-50,-15,-2,5,35,40,60,110,142,147,155
    };
    int turn = 4096/6 + (-tilt>>1) + 4*screenSum;
    int mask = 4*depth + 16*screenSum;
    glColor(RGB15(30,31,24));
    for (unsigned i = 0; i < count; i++) {
        int angle = degrees[i]*4096/360 + turn;
        int weight = (cosLerp(8*(angle-xy))+6963)*((cosLerp(8*(12*angle+mask))+4096)>>1)>>12;
        if (weight > 6144) weight = 6144;
        // The atlas doubles the dim CLUT strokes. Halve modulation
        // again for the minimum nonzero opacity of A3I5.
        int alpha = rate*weight>>22;
        if (alpha < 1) continue;
        int a = cosLerp(8*angle)*unit>>12, b = sinLerp(8*angle)*unit>>12;
        int px = x+43*a/16, py = y-43*b/16;
        int dx = 47*a/16, dy = 47*b/16;
        if (abs(px)+abs(dx)+abs(dy) > 32767 || abs(py)+abs(dx)+abs(dy) > 32767) continue;
        glPolyFmt(POLY_ALPHA(alpha) | POLY_ID(45+i) | POLY_CULL_NONE);
        glBegin(GL_QUADS);
        glTexCoord2t16(96*16,64*16);  glVertex3v16(px-dx,py+dy,-w);
        glTexCoord2t16(127*16,64*16); glVertex3v16(px+dy,py+dx,-w);
        glTexCoord2t16(127*16,95*16); glVertex3v16(px+dx,py-dy,-w);
        glTexCoord2t16(96*16,95*16);  glVertex3v16(px-dy,py-dx,-w);
        glEnd();
    }
}

// Project the animated torso attachment with the same matrix as Harry.
// Let the W buffer hide the glow behind walls and the player's body.
static void drawLamp(const Flashlight *lamp, const int *clip, int scaleX, int scaleY,
                     int near, int projection, int power)
{
    int x = lamp->x*8, y = -lamp->y*8, z = -lamp->z*8;
    int w = transform(clip+3,x,y,z);
    if (w <= near || w >= 32768 || w/8 <= projection/2) {
        flareRate = 0;
        return;
    }
    int cx = transform(clip,x,y,z), cy = transform(clip+1,x,y,z);
    if (abs(cx) >= w || abs(cy) >= w) {
        flareRate /= 2;
        return;
    }
    int px = cx*scaleX>>12, py = cy*scaleY>>12;
    int dx = (clip[0]*lamp->dx - clip[4]*lamp->dy - clip[8]*lamp->dz)>>12;
    int dy = (clip[1]*lamp->dx - clip[5]*lamp->dy - clip[9]*lamp->dz)>>12;
    int dw = (clip[3]*lamp->dx - clip[7]*lamp->dy - clip[11]*lamp->dz)>>12;
    dx = dx*scaleX>>12;
    dy = dy*scaleY>>12;
    // WorldEnvRender_LightScreenAngleGet. The cross product supplies
    // the tilt sine and the direction of the halo in PS1 screen space.
    int a = (w*dx - px*dw)>>12;
    int b = (py*dw - w*dy)>>12;
    int c = (py*dx - px*dy)>>12;
    int cosine = (px*dx + py*dy + w*dw)>>12;
    int tilt = fixedAngle(sqrt32((unsigned)a*a + (unsigned)b*b + (unsigned)c*c), cosine);
    if (tilt < 75*4096/360) {
        flareRate /= 2;
        return;
    }
    int xy = fixedAngle(b,a);
    int depth = w/8;
    int target = flareTarget(tilt, depth, power);
    // shLensFlareDraw closes half the remaining difference each draw.
    flareRate += (target-flareRate)/2;
    int rate = flareRate;
    unsigned budget = particleBudget(22,4);
    if (budget < 5) return;

    // The PS1 tests a single white seed, then sends visible sprites to
    // front_ot. Without a framebuffer readback, clear the near-facing
    // shirt by the same 32 Q8 units as the other light sprites. Retain
    // the W test against foreground scenery and behind Harry.
    int screenSum = px*projection/w - py*projection/w;
    if (tilt > 1024) {
        int biased = w-256 > near ? w-256 : near;
        px = px*biased/w;
        py = py*biased/w;
        w = biased;
    }
    int unit = w*16/projection;
    int sine = sinLerp(tilt*8);
    int offsetX = ((sine*cosLerp(xy*8)>>12)*unit)>>12;
    int offsetY = ((sine*sinLerp(xy*8)>>12)*unit)>>12;
    int scale = ((rate+12288)>>2)*unit>>12;
    // The USA sprites add CLUT colours. Use the existing A3I5 atlas
    // and modulate polygon opacity instead. Contract the white seed as
    // the light turns away so a dim source does not become a solid disc.
    int halo = (rate+12288)*5>>14;
    if (rate < 1024) halo = halo*rate/1024;
    glColor(RGB15(30,29,19));
    flareQuad(px+5*offsetX/16,py-5*offsetY/16,w,30*scale/16,0,halo,40);
    int bloom = rate < 2048 ? rate*3/2048 : 3;
    flareQuad(px+18*offsetX/16,py-18*offsetY/16,w,48*scale/16,0,bloom,41);
    glColor(RGB15(31,31,30));
    int core = unit*rate*7/(5*4096);
    if (core > unit) core = unit;
    int centre = power/128 + rate/256;
    if (rate < 1024) centre = centre*rate/1024;
    flareQuad(px,py,w,11*unit/16,0,centre,42);
    flareQuad(px,py,w,5*core/16,0,power/8,43);
    glColor(RGB15(29,22,10));
    flareQuad(-3*px/10,-3*py/10,w,28*scale/16,1,rate/960,44);
    if (budget > 5) {
        glColor(RGB15(20,31,20));
        flareQuad(px/5,py/5,w,scale,1,rate/960,39);
        flareStreaks(px,py,w,unit,rate,xy,tilt,screenSum,depth,budget-6);
    }
}

// func_80064FC0 projects a BG_ETC glow and biases its ordering by 32 Q8
// units. Move the quad along the eye ray to keep its screen footprint.
static void drawGlow(const PropGlow *glow, RoomOrigin origin, const int *clip,
                     int scaleX, int scaleY, int near)
{
    int x = glow->x*8-origin.x/2, y = -glow->y*8, z = origin.z/2-glow->z*8;
    int w = transform(clip+3,x,y,z);
    if (w <= near || w >= 32768) return;
    int cx = transform(clip,x,y,z), cy = transform(clip+1,x,y,z);
    if (abs(cx) > w*5/4 || abs(cy) > w*5/4) return;
    unsigned budget = particleBudget(2,4);
    if (!budget) return;
    int depth = w-256 > near ? w-256 : near;
    int bias = depth*4096/w;
    int px = (cx*scaleX>>12)*bias>>12, py = (cy*scaleY>>12)*bias>>12;
    int radius = glow->radius*bias>>13;
    if (glow->flame) {
        // A3I5 approximates the PS1 additive quad. Modulate the fringe
        // independently so the core stays visible against dark walls.
        unsigned jitter = effectRandom();
        radius += (int)(jitter & 127)-64;
        glColor(RGB15(31,19,6));
        if (budget > 1) flareQuad(px,py,depth,radius,3,12+((jitter>>7)&7),61);
        glColor(RGB15(31,28,15));
        flareQuad(px,py,depth,radius/2,3,31,62);
        return;
    }
    // Separate the bright center from the dim additive fringe to keep
    // the coarse A3I5 alpha steps from covering the illuminated face.
    if (budget > 1) {
        glColor(RGB15(31,12,12));
        flareQuad(px,py,depth,3*radius/4,0,4,61);
    }
    glColor(RGB15(31,3,3));
    flareQuad(px,py,depth,radius/4,0,31,62);
}

static unsigned beamTint(BeamColor color, int value)
{
    return RGB15(color == BeamGreen ? 0 : value, color == BeamRed ? 0 : value, 0);
}

// Particle_HyperBlasterBeamDraw fades over sixteen strips. Offset their
// edges in eye space for a one-pixel line, retaining W depth at both ends.
static void drawBeam(const CombatBeam *beam, RoomOrigin origin, const int *clip,
                     int scaleX, int scaleY, int scalePixel, int near)
{
    int dx = beam->to.x-beam->from.x, dy = beam->to.y-beam->from.y, dz = beam->to.z-beam->from.z;
    int length = sqrt32((dx/16)*(dx/16)+(dy/16)*(dy/16)+(dz/16)*(dz/16));
    int steps = 1+length/256;
    if (steps > 16) steps = 16;
    unsigned available = particleBudget(steps+1,4);
    if (!available) return;
    int x = (beam->from.x-origin.x)/2, y = -beam->from.y/2, z = (origin.z-beam->from.z)/2;
    int px = 0, py = 0, depth = 0;
    bool previous = false;
    GFX_TEX_FORMAT = 0;
    glPolyFmt(POLY_ALPHA(16) | POLY_ID(42) | POLY_CULL_NONE);
    int stride = 4096/steps;
    for (int i=0; i<=steps && available; i++) {
        int t = i == steps ? 4096 : i*stride;
        int bx = x+((dx*t)>>13), by = y-((dy*t)>>13), bz = z-((dz*t)>>13);
        int w = transform(clip+3,bx,by,bz);
        int sx = transform(clip,bx,by,bz)*scaleX>>12;
        int sy = transform(clip+1,bx,by,bz)*scaleY>>12;
        if (w <= near || w >= 32768 || abs(sx) >= 32256 || abs(sy) >= 32256) {
            previous = false;
            continue;
        }
        if (previous) {
            int side = ((sx > px) == (sy > py)) ? -1 : 1;
            int a = depth*scalePixel>>12, b = w*scalePixel>>12;
            int value = 31-2*(i-1);
            glBegin(GL_QUADS);
            glColor(beamTint(beam->color,value));
            glVertex3v16(px,py,-depth);
            glVertex3v16(px+side*a,py+a,-depth);
            glColor(beamTint(beam->color,value > 2 ? value-2 : 0));
            glVertex3v16(sx+side*b,sy+b,-w);
            glVertex3v16(sx,sy,-w);
            glEnd();
            available--;
        }
        px = sx;
        py = sy;
        depth = w;
        previous = true;
    }
    if (previous && beam->hit && available) {
        int radius = depth*scalePixel>>11;
        int w = depth > near+32 ? depth-32 : near+1;
        glColor(beamTint(beam->color,24));
        glPolyFmt(POLY_ALPHA(27) | POLY_ID(43) | POLY_CULL_NONE);
        glBegin(GL_TRIANGLES);
        glVertex3v16(px-radius,py+radius,-w);
        glVertex3v16(px+radius,py+radius,-w);
        glVertex3v16(px,py-radius,-w);
        glEnd();
    }
}

// MAP0_S00 func_800CD8E8 and func_800CE02C project the top left of each
// FT4 and size its square in 320-wide PS1 pixels from Q8 eye depth.
static void drawInsects(const int *clip, RoomOrigin origin, int scaleX, int scaleY, int near, int projection)
{
    unsigned available = particleBudget(InsectCount,4);
    GFX_TEX_FORMAT = (weatherTexture.offset>>3) | (TEXTURE_SIZE_128<<20) |
                     (TEXTURE_SIZE_16<<23) | (GL_RGB16<<26) | GL_TEXTURE_COLOR0_TRANSPARENT;
    for (unsigned i = 0; i < InsectCount && available; i++) {
        bool ground = i < GroundCount;
        CameraVector p = bugs.swarm.insects[i].position;
        int x = ((p.x>>4)-(origin.x>>4))*8, y = -(p.y>>4)*8, z = ((origin.z>>4)-(p.z>>4))*8;
        int w = transform(clip+3,x,y,z), depth = w>>3;
        if (depth < (ground ? 66 : 2) || depth >= 2046) continue;
        int cx = transform(clip,x,y,z), cy = transform(clip+1,x,y,z);
        if (cx >= w || cx < -w-w/10 || cy <= -w || cy > w+w/7) continue;
        // The GTE projects these sprites below the scene's near plane.
        // Keep X/W and Y/W and use the original depth for the PS1 size.
        if (w <= near) {
            cx = cx*(near+1)/w;
            cy = cy*(near+1)/w;
            w = near+1;
        }
        int px = cx*scaleX>>12, py = cy*scaleY>>12;
        int size = 16-(depth>>4);
        int side = w*(size < 3 ? 3 : size)/projection;
        int u = (ground ? 64 : 0) + 16*((i+bugs.tick/2)&3);
        GFX_PAL_FORMAT = 2*(weatherTexture.firstPalette+ground);
        // Dark alpha substitutes for PS1 page 76's subtractive blend.
        glColor(ground ? 0 : lightingInsectColor());
        glPolyFmt(POLY_ALPHA(ground ? 24 : 31) | POLY_ID(1+i%62) | POLY_CULL_NONE);
        glBegin(GL_QUADS);
        glTexCoord2t16(u*16,0);            glVertex3v16(px,py,-w);
        glTexCoord2t16((u+16)*16,0);       glVertex3v16(px+side,py,-w);
        glTexCoord2t16((u+16)*16,15*16);   glVertex3v16(px+side,py-side,-w);
        glTexCoord2t16(u*16,15*16);        glVertex3v16(px,py-side,-w);
        glEnd();
        available--;
    }
}

// Particle_RainDraw uses a one-pixel streak and then a floor-aligned
// expanding ring. Draw against the room depth buffer using the eight
// source CLUTs. Half alpha with doubled modulation replaces additive blend.
static void drawRain(const int *clip, RoomOrigin origin, int scaleX, int scaleY, int near, int projection)
{
    unsigned available = particleBudget(rain.count,4);
    GFX_TEX_FORMAT = ((weatherTexture.offset+1024)>>3) | (TEXTURE_SIZE_32<<20) |
                     (TEXTURE_SIZE_16<<23) | (GL_RGB16<<26) | GL_TEXTURE_COLOR0_TRANSPARENT;
    for (unsigned i = 0; i < rain.count && available; i++) {
        const Raindrop *p = &pool.weather[snow.count+i].drop;
        if (!p->state) continue;
        int x = (rain.x-origin.x+p->x)/2, y = -p->y/2, z = (origin.z-rain.z-p->z)/2;
        int w = transform(clip+3,x,y,z);
        if (w <= near || w >= 32752) continue;
        int cx = transform(clip,x,y,z), cy = transform(clip+1,x,y,z);
        if (abs(cx)>w+w/2 || abs(cy)>w+w/2) continue;
        int depth = w>>4;
        GFX_PAL_FORMAT = 2*(weatherTexture.firstPalette+2+(depth>63 && depth<256 ? depth>>5 : 0));
        glPolyFmt(POLY_ALPHA(15) | POLY_ID(1+i%62) | POLY_CULL_NONE);
        if (p->state == 1) {
            int tx = (rain.x-origin.x+p->tailX)/2, ty = -p->tailY/2, tz = (origin.z-rain.z-p->tailZ)/2;
            int tw = transform(clip+3,tx,ty,tz);
            if (tw <= near || tw >= 32752) continue;
            int px = cx*scaleX>>12, py = cy*scaleY>>12;
            int qx = transform(clip,tx,ty,tz)*scaleX>>12, qy = transform(clip+1,tx,ty,tz)*scaleY>>12;
            int width = w/projection, tail = tw/projection;
            glColor(lightingRainColor(tw>>3,0));
            glBegin(GL_QUADS);
            glTexCoord2t16(10*16,0);     glVertex3v16(qx,qy,-tw);
            glTexCoord2t16(13*16,0);     glVertex3v16(qx+tail,qy,-tw);
            glTexCoord2t16(13*16,16*16); glVertex3v16(px+width,py,-w);
            glTexCoord2t16(10*16,16*16); glVertex3v16(px,py,-w);
        } else {
            int radius = (p->state<<rain.rippleShift)/2;
            glColor(lightingRainColor(w>>3,p->state));
            glBegin(GL_QUADS);
            for (int j=0; j<4; j++) {
                bool right = j==1 || j==2, lower = j>=2;
                int sx = right ? x+radius : x-radius, sz = lower ? z-radius : z+radius;
                int u = transform(clip,sx,y,sz)*scaleX>>12, v = transform(clip+1,sx,y,sz)*scaleY>>12;
                int sw = transform(clip+3,sx,y,sz);
                glTexCoord2t16(right ? 31*16 : 16*16,lower ? 15*16 : 0);
                glVertex3v16(u,v,1-sw);
            }
        }
        glEnd();
        available--;
    }
}

void particlesDraw(const int clip[16], int horizontal, int vertical, int near, int projection,
                   const Flashlight *lamp, const PropGlow *glow, const CombatBeam *beam)
{
    int power = lamp ? lightingFlarePower() : 0;
    if (!power) flareRate = 0;
    bool textured = activeEffects || power || glow;
    if (!snow.anchored && !textured && !beam && !bugs.visible) return;
    RoomOrigin origin = roomOrigin();
    int scaleX = horizontal*4096/near, scaleY = vertical*4096/near;
    int scalePixel = 5120/projection;
    if (textured) {
        GFX_TEX_FORMAT = ((EnemyTextureOffset+EffectTextureOffset)>>3) | (TEXTURE_SIZE_128<<20) |
                         (TEXTURE_SIZE_256<<23) | (GL_RGB32_A3<<26);
        GFX_PAL_FORMAT = 2*EffectFirstPalette;
    }
    if (activeEffects) drawEffects(clip, origin, scaleX, scaleY, near);
    else glLoadIdentity();
    if (glow) drawGlow(glow, origin, clip, scaleX, scaleY, near);
    if (power) drawLamp(lamp, clip, scaleX, scaleY, near, projection, power);
    if (beam) drawBeam(beam, origin, clip, scaleX, scaleY, 3277/projection, near);
    if (bugs.visible) drawInsects(clip,origin,scaleX,scaleY,near,projection);
    if (!snow.anchored) return;
    if (rain.count) drawRain(clip,origin,scaleX,scaleY,near,projection);
    if (!snow.count) return;
    unsigned available = particleBudget(snow.count, 3);
    if (!available) return;
    GFX_TEX_FORMAT = 0;
    glColor(lightingSnowColor());
    for (unsigned i = 0; i < snow.count && available > 0; i++) {
        const Flake *p = &pool.weather[i].flake;
        int x = snow.x+p->x, z = snow.z+p->z;
        reflect(&x, &z);
        x = (x-origin.x)/2;
        z = (origin.z-z)/2;
        int y = p->height/2;
        int w = transform(clip+3, x, y, z);
        if (w <= near || w >= 32768) continue;
        int cx = transform(clip, x, y, z), cy = transform(clip+1, x, y, z);
        if (abs(cx) >= w || abs(cy) >= w) continue;
        int px = cx*scaleX>>12, py = cy*scaleY>>12;
        int size = w < 4096 ? 3 : 2;
        int width = (w*scalePixel*size)>>12;
        unsigned alpha = ((32-p->rest)*(w < 4096 ? 17 : 10))>>5;
        if (!alpha) continue;
        glPolyFmt(POLY_ALPHA(alpha) | POLY_ID(1+i%62) | POLY_CULL_NONE);
        glBegin(GL_TRIANGLES);
        glVertex3v16(px, py, -w);
        glVertex3v16(px, py-width, -w);
        glVertex3v16(px+width, py, -w);
        glEnd();
        available--;
    }
}
