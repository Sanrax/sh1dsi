// SPDX-License-Identifier: GPL-3.0-only
// Adapted from the USA 1.1 Particle_SnowInitialize, Particle_MovementUpdate
// and Particle_SnowDraw routines. Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "lighting.h"
#include "particles.h"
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
    Flake flakes[MaxSnow];
    Smoke smoke[MaxSmoke];
} pool;
static bool smokeReady;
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

void particlesEnter(const RoomEnvironment *env, const SnowRegion *region)
{
    memset(combatEffects, 0, sizeof combatEffects);
    activeEffects = 0;
    effectSeed = env->overlay;
    smokeReady = false;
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
        Flake *p = &pool.flakes[i];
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
    if (!snow.count) return;
    int dx = (view->watchX-view->x)/16, dz = (view->watchZ-view->z)/16;
    int length = sqrt32(dx*dx+dz*dz);
    int x = view->x + (length ? dx*3*Metre/length : 0);
    int z = view->z + (length ? dz*3*Metre/length : 0);
    if (snow.anchored && (snow.x != x || snow.z != z)) {
        int mx = snow.x-x, mz = snow.z-z;
        bool cut = abs(mx)>10000 || abs(mz)>10000 || mx*mx+mz*mz > 10000*10000;
        for (unsigned i = 0; i < snow.count; i++) move(&pool.flakes[i], mx, mz, cut);
    }
    snow.x = x;
    snow.z = z;
    snow.anchored = true;
}

bool particlesTick(void)
{
    bool changed = advanceEffects();
    if (!snow.count || (++snow.tick & 1)) return changed;
    for (unsigned i = 0; i < snow.count; i++) {
        Flake *p = &pool.flakes[i];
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
    return true;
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
    if (snow.count) return;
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
    GFX_TEX_FORMAT = ((EnemyTextureOffset+EffectTextureOffset)>>3) | (TEXTURE_SIZE_128<<20) |
                     (TEXTURE_SIZE_256<<23) | (GL_RGB32_A3<<26);
    GFX_PAL_FORMAT = 2*EffectFirstPalette;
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
void particlesDraw(const int clip[16], int horizontal, int vertical, int near, int projection)
{
    if (!snow.anchored && !activeEffects) return;
    RoomOrigin origin = roomOrigin();
    int scaleX = horizontal*4096/near, scaleY = vertical*4096/near;
    int scalePixel = 5120/projection;
    if (activeEffects) drawEffects(clip, origin, scaleX, scaleY, near);
    else glLoadIdentity();
    if (!snow.anchored) return;
    unsigned available = particleBudget(snow.count, 3);
    if (!available) return;
    GFX_TEX_FORMAT = 0;
    glColor(lightingSnowColor());
    for (unsigned i = 0; i < snow.count && available > 0; i++) {
        const Flake *p = &pool.flakes[i];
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
