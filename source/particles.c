// SPDX-License-Identifier: GPL-3.0-only
// Adapted from the USA 1.1 Particle_SnowInitialize, Particle_MovementUpdate
// and Particle_SnowDraw routines. Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdlib.h>
#include "lighting.h"
#include "particles.h"

enum { MaxSnow = 300, Metre = 4096 };
typedef struct {
    int16_t x, z, dx, dz;
    uint16_t height, speed;
    uint8_t rest;
} Flake;
static Flake flakes[MaxSnow];
static struct {
    uint32_t seed;
    unsigned count, tick;
    int x, z, radius, height;
    int west, east, south, north;
    bool anchored;
} snow;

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
        Flake *p = &flakes[i];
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
        for (unsigned i = 0; i < snow.count; i++) move(&flakes[i], mx, mz, cut);
    }
    snow.x = x;
    snow.z = z;
    snow.anchored = true;
}

bool particlesTick(void)
{
    if (!snow.count || (++snow.tick & 1)) return false;
    for (unsigned i = 0; i < snow.count; i++) {
        Flake *p = &flakes[i];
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

// Last pass. Reuse the room clip matrix to reject offscreen particles before
// submission. Eye-space triangles retain W depth and constant pixel sizes.
void particlesDraw(const int clip[16], int horizontal, int vertical, int near, int projection)
{
    if (!snow.anchored) return;
    RoomOrigin origin = roomOrigin();
    // Leave headroom for commands still in the geometry FIFO.
    int available = (6144-384-(int)GFX_VERTEX_RAM_USAGE)/3;
    int polygons = 2048-128-(int)GFX_POLYGON_RAM_USAGE;
    if (available > polygons) available = polygons;
    if (available <= 0) return;
    int scaleX = horizontal*4096/near, scaleY = vertical*4096/near;
    int scalePixel = 5120/projection;
    glLoadIdentity();
    GFX_TEX_FORMAT = 0;
    glColor(lightingSnowColor());
    for (unsigned i = 0; i < snow.count && available > 0; i++) {
        const Flake *p = &flakes[i];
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
