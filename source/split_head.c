// SPDX-License-Identifier: GPL-3.0-only
// States, hit volumes and frame ranges from MAP1_S05 SplitHead_Control.
// Copyright (C) 2026 shdecompilations
#include <math.h>
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "arena.h"
#include "collision.h"
#include "split_head.h"

enum {
    Bones = 25, FrameStride = 234, TextureBytes = 8192, FirstPalette = 79,
    WheelX = 80688, WheelZ = -78240, WheelRadius = 8128,
    BossRadius = 6963, HarryRadius = 1228, ArenaRadius = 2304,
    ClosedMesh = 64, OpenMesh = 128,
    Roar = 0, Bite = 14, Lunge = 41, Recoil = 51,
    HoldBite = 34, FallClosed = 94, FallOpen = 115, Rest = 162, Walk = 172,
    RoarHealth = 24000, ShotRange = 12*4096
};
enum { FootstepTone, LungeTone, RoarTone, BiteTone, DefeatTone, BiteContactTone, HurtTone, ToneCount };
typedef struct { int8_t parent, rotation, translation, offset[3]; } Bone;
typedef struct { int16_t xyz[3]; uint16_t bone; } Vertex;
typedef struct { uint16_t vertex; uint8_t u, v; } Corner;
typedef struct { uint8_t palette, sides; uint16_t count; } Batch;
typedef struct { int16_t r[3][3]; int t[3]; } Matrix;
typedef struct { int x, y, z; } Point;
typedef struct { uint32_t offset, bytes; uint16_t rate; uint8_t volume, pan; } Tone;
typedef enum { Waiting, Circling, Approaching, Lunging, Pausing, Roaring, Biting,
               Recoiling, Falling, Defeated, Seizing } BossState;
_Static_assert(sizeof(Bone) == 6 && sizeof(Vertex) == 8 && sizeof(Corner) == 4 &&
               sizeof(Batch) == 4 && sizeof(Tone) == 12, "Split Head asset layout");

static Bone bones[Bones];
static int8_t motion[202][FrameStride];
static Vertex vertices[294];
static Corner corners[1550];
static Batch batches[15];
static unsigned vertexCount, batchCount;
static Tone tones[ToneCount];
// Sound channels read from ARM9 memory even after a diagnostic room jump.
static uint8_t samples[369824] __attribute__((aligned(4)));
static BossState bossState;
static int bossX, bossZ, bossYaw, speed, heading, courseAge;
static int first, last, bossFrame, blendFrom, blend, pauseAge;
static int health;
static uint32_t pelletRng;
static bool detouring, enraged, wounded;
static Matrix pose[Bones];
static bool poseDirty, hurtSound;

bool splitHeadKilled(void) { return vertexCount && health == 0; }

bool splitHeadLoad(const char *directory)
{
    char path[64];
    int size = snprintf(path, sizeof path, "%s/splithead.dat", directory);
    if (size < 0 || (size_t)size >= sizeof path) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    struct { char magic[4]; uint16_t vertices, batches; uint32_t corners, bytes; } h;
    bool valid = fread(&h, sizeof h, 1, file) == 1 && !memcmp(h.magic, "SHB3", 4) &&
                 h.vertices && h.vertices <= sizeof vertices/sizeof vertices[0] &&
                 h.batches && h.batches <= sizeof batches/sizeof batches[0] &&
                 h.corners && h.corners <= sizeof corners/sizeof corners[0] &&
                 h.bytes && h.bytes <= sizeof samples && !(h.bytes & 3) &&
                 fread(bones, sizeof bones, 1, file) == 1 && fread(motion, sizeof motion, 1, file) == 1 &&
                 fread(vertices, sizeof vertices[0], h.vertices, file) == h.vertices;
    for (unsigned i = 1; valid && i < Bones; i++) {
        const Bone *b = &bones[i];
        valid = b->parent >= 0 && b->parent < i && b->rotation >= 0 && b->rotation < 25 &&
                b->translation >= -1 && b->translation < 3;
    }
    for (unsigned i = 0; valid && i < h.vertices; i++) valid = vertices[i].bone < Bones;
    unsigned offset = 0;
    for (unsigned i = 0; valid && i < h.batches; i++) {
        Batch *b = &batches[i];
        valid = fread(b, sizeof *b, 1, file) == 1 &&
                (b->palette < 4 || (b->palette & ~3) == ClosedMesh || (b->palette & ~3) == OpenMesh) &&
                (b->sides == 3 || b->sides == 4) &&
                b->count && !(b->count%b->sides) && b->count <= h.corners-offset &&
                fread(corners+offset, sizeof corners[0], b->count, file) == b->count;
        if (valid) offset += b->count;
    }
    valid = valid && offset == h.corners;
    for (unsigned i = 0; valid && i < offset; i++)
        valid = corners[i].vertex < h.vertices && corners[i].u < 128 && corners[i].v < 128;
    uint16_t palettes[4*16];
    uint8_t *texture = valid ? malloc(TextureBytes) : NULL;
    valid = texture && fread(palettes, sizeof palettes, 1, file) == 1 &&
            fread(texture, TextureBytes, 1, file) == 1 && fread(tones, sizeof tones, 1, file) == 1;
    for (unsigned i = 0; valid && i < ToneCount; i++) {
        const Tone *tone = &tones[i];
        valid = tone->bytes && tone->rate && tone->volume <= 127 && tone->pan <= 127 &&
                !((tone->offset|tone->bytes)&3) && tone->offset <= h.bytes && tone->bytes <= h.bytes-tone->offset;
    }
    valid = valid && fread(samples, h.bytes, 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (valid) {
        DC_FlushRange(samples, h.bytes);
        vramSetBankD(VRAM_D_LCD);
        vramSetBankE(VRAM_E_LCD);
        memcpy(VRAM_D, texture, TextureBytes);
        memcpy((uint16_t *)VRAM_E+16*FirstPalette, palettes, sizeof palettes);
        vramSetBankE(VRAM_E_TEX_PALETTE);
        vramSetBankD(VRAM_D_TEXTURE_SLOT1);
        vertexCount = h.vertices;
        batchCount = h.batches;
        bossX = 80773;
        bossZ = -53657;
        heading = bossYaw = 2048;
        bossState = Waiting;
        first = Rest;
        last = Rest+9;
        bossFrame = Rest*4096;
        blend = speed = pauseAge = 0;
        courseAge = 2458;
        health = 25500;
        pelletRng = 0;
        detouring = enraged = wounded = false;
        poseDirty = true;
        hurtSound = false;
    }
    free(texture);
    return valid;
}

static void sound(unsigned id)
{
    const Tone *t = &tones[id];
    soundPlaySample(samples+t->offset, SoundFormat_16Bit, t->bytes, t->rate, t->volume, t->pan, false, 0);
}

static int direction(int dx, int dz)
{
    return (int)(atan2f(dx,dz)*(4096.0f/(2*3.141592653589793f))) & 4095;
}

static int angleDifference(int a, int b) { return ((a-b+2048)&4095)-2048; }

static bool wheelBlocks(int fromX, int fromZ, int x, int z, int radius)
{
    int dx = (x-fromX)/16, dz = (z-fromZ)/16;
    int cx = (WheelX-fromX)/16, cz = (WheelZ-fromZ)/16;
    int along = cx*dx + cz*dz;
    int length = dx*dx+dz*dz;
    if (along <= 0 || along >= length) return false;
    int64_t cross = (int64_t)cx*dz-(int64_t)cz*dx;
    return cross*cross < (int64_t)length*radius*radius;
}

static bool clipLoops(void) { return first == Roar || first == HoldBite || first >= Rest; }

static void setClip(int start, int end)
{
    blendFrom = bossFrame >> 12;
    first = start;
    last = end;
    bossFrame = start*4096;
    blend = 4096;
    poseDirty = true;
}

static void chooseCourse(int x, int z, int toward)
{
    const int clearance = (WheelRadius+ArenaRadius+128)/16;
    detouring = wheelBlocks(bossX,bossZ,x,z,clearance);
    if (!detouring) {
        heading = toward;
        return;
    }
    // Follow a tangent on this side of the wheel. Use the measured chest
    // clearance so the rest of the body can turn without going through it.
    int dx = (WheelX-bossX)/16, dz = (WheelZ-bossZ)/16;
    int ahead = dx*dx+dz*dz-clearance*clearance;
    int side = bossX > WheelX+512 ? -1 : 1;
    int tangent = ahead > 0 ? (int)(atan2f(clearance,sqrt32(ahead))*651.89865f) : 1024;
    heading = (direction(WheelX-bossX,WheelZ-bossZ)+side*tangent)&4095;
}

static int follow(int value, int goal, int amount)
{
    int difference = goal-value;
    if (difference < -amount) difference = -amount;
    if (difference > amount) difference = amount;
    return value+difference;
}

void splitHeadTick(int x, int z, int dt)
{
    if (!vertexCount || bossState == Defeated) return;
    int dx = (x-bossX)/16, dz = (z-bossZ)/16;
    int distance = sqrt32(dx*dx+dz*dz)*16;
    int toward = distance ? direction(dx,dz) : bossYaw;
    int facing = abs(angleDifference(toward,bossYaw));
    int rate = 6, turnRate = 341, accel = 3277, targetSpeed = 0;
    bool exposedPath = !wheelBlocks(bossX,bossZ,x,z,WheelRadius/16);
    bool strideEnd = !blend && ((bossFrame >> 12) >= 199 || (bossFrame >> 12) <= 174);
    bool onLastFrame = !blend && bossFrame >= last*4096;
    int roamingSpeed = enraged ? 9830 : 4915;
    if (bossState == Waiting) {
        bossState = Circling;
        setClip(Walk,Walk+29);
    }
    if (health < RoarHealth && !enraged &&
        (bossState == Pausing || (first == Walk && strideEnd))) {
        bossState = Roaring;
        enraged = true;
        pauseAge = 0;
        heading = bossYaw;
        setClip(Roar,Roar+13);
        sound(RoarTone);
    }
    if (bossState == Circling) {
        courseAge += dt;
        if (courseAge >= (enraged ? 1638 : 2458)) {
            chooseCourse(x,z,toward);
            courseAge = 0;
        }
        int courseError = abs(angleDifference(heading,bossYaw));
        targetSpeed = courseError < 683 ? roamingSpeed : 0;
        if (!detouring && courseError <= 341 && distance <= (enraged ? 19661 : 23552) &&
            (!enraged || facing > 43))
            targetSpeed = -roamingSpeed;
        if (distance < (enraged ? 16384 : 26214) && facing < 171 && exposedPath)
            bossState = Approaching;
    }
    if (bossState == Approaching) {
        heading = toward;
        accel = enraged ? 9830 : 16384;
        if (!exposedPath || facing > 1024) {
            bossState = Circling;
            courseAge = 2458;
        } else if (distance > (enraged ? 14336 : 16384)) targetSpeed = 9830;
        else {
            accel = enraged ? 19661 : 65536;
            // Both attacks start between authored strides.
            if (strideEnd) {
                bossState = enraged ? Biting : Lunging;
                setClip(enraged ? Bite : Lunge, enraged ? 40 : 50);
                sound(enraged ? BiteTone : LungeTone);
            }
        }
    }
    if (bossState == Lunging || bossState == Biting) {
        rate = 12;
        turnRate = 171;
        heading = toward;
        if (bossState == Biting) {
            accel = 4915;
            targetSpeed = distance >= 11469 ? 2458 : 0;
        }
        if (onLastFrame && !blend) {
            pauseAge = 0;
            bossState = wounded ? Recoiling : Pausing;
            setClip(wounded ? Recoil : Rest, wounded ? Recoil+9 : Rest+9);
            wounded = false;
        }
    } else if (bossState == Roaring) {
        rate = 3;
        pauseAge += dt;
        if (pauseAge >= 26214) {
            bossState = Circling;
            courseAge = 2458;
            setClip(Walk,Walk+29);
        }
    } else if (bossState == Recoiling) {
        rate = 12;
        if (onLastFrame) {
            bossState = Pausing;
            setClip(Rest,Rest+9);
        }
    } else if (bossState == Seizing) {
        rate = 2;
        accel = 4915;
    } else if (bossState == Falling) {
        accel = 4096;
        rate = first == FallOpen ? 1 : 2;
        if (onLastFrame) bossState = Defeated;
    } else if (bossState == Pausing) {
        pauseAge += dt;
        if (pauseAge >= 4096) {
            bossState = Circling;
            courseAge = 2458;
            setClip(Walk,Walk+29);
        }
    }
    bossYaw = follow(bossYaw, bossYaw+angleDifference(heading,bossYaw), turnRate*dt >> 12)&4095;
    speed = follow(speed,targetSpeed,accel*dt >> 12);
    int step = (speed*dt) >> 12;
    collisionMoveActor(&bossX,&bossZ,(sinLerp(bossYaw*8)*step)>>12,(cosLerp(bossYaw*8)*step)>>12,0,ArenaRadius);
    if (first == Walk) {
        rate = abs(speed)*93/(10*4096);
        if (bossState == Approaching && distance <= 16384) rate = 24;
        else if (bossState == Approaching && rate < 12) rate = 12;
        if (speed < 0) rate = -rate;
    }
    if (blend) {
        int rate = 8;
        switch (first) {
        case Walk: case FallClosed: rate = 4; break;
        case Lunge: rate = 18; break;
        case Roar: case HoldBite: rate = 2; break;
        case Recoil: rate = 12; break;
        }
        blend = follow(blend,0,first == FallOpen ? dt/2 : rate*dt);
    } else {
        int previous = bossFrame >> 12;
        bossFrame += rate*dt + ((first == Roar || first == FallOpen) ? dt/2 : 0);
        if (clipLoops()) {
            int length = (last-first+1)*4096;
            if (bossFrame < first*4096) bossFrame += length;
            if (bossFrame >= (last+1)*4096) bossFrame -= length;
        } else if (bossFrame > last*4096) bossFrame = last*4096;
        int key = bossFrame >> 12;
        if (first == Walk && key != previous && (key == Walk || key == 187)) sound(FootstepTone);
    }
    poseDirty = true;
}

static int dot(const int16_t row[3], const int16_t vector[3])
{
    return (row[0]*vector[0]+row[1]*vector[1]+row[2]*vector[2]) >> 12;
}

static const Matrix *skeleton(void)
{
    if (!poseDirty) return pose;
    poseDirty = false;
    int key = bossFrame >> 12;
    int next = key < last ? key+1 : clipLoops() ? first : last;
    const int8_t *a = motion[blend ? blendFrom : key];
    const int8_t *b = motion[blend ? first : next];
    int mix = blend ? 4096-blend : bossFrame & 4095;
    pose[0] = (Matrix){.r = {{4096,0,0}, {0,4096,0}, {0,0,4096}}};
    for (unsigned i = 1; i < Bones; i++) {
        const Bone *bone = &bones[i];
        const Matrix *parent = &pose[(unsigned)bone->parent];
        int16_t columns[3][3], t[3];
        for (unsigned j = 0; j < 3; j++) {
            int pos = 3*bone->translation + (int)j;
            t[j] = bone->translation < 0 ? 4*bone->offset[j] : 4*a[pos]+((b[pos]-a[pos])*mix >> 10);
            for (unsigned k = 0; k < 3; k++) {
                int n = 9+9*bone->rotation+3*k+j;
                columns[j][k] = 32*a[n]+((b[n]-a[n])*mix >> 7);
            }
        }
        for (unsigned j = 0; j < 3; j++) {
            pose[i].t[j] = parent->t[j]+dot(parent->r[j],t);
            for (unsigned k = 0; k < 3; k++) pose[i].r[j][k] = dot(parent->r[j],columns[k]);
        }
    }
    return pose;
}

static Point landmark(const Matrix *m, int c, int s, int16_t x, int16_t y, int16_t z)
{
    int16_t offset[] = {x, y, z};
    int localX = m->t[0] + dot(m->r[0],offset);
    int localZ = m->t[2] + dot(m->r[2],offset);
    return (Point){bossX+((c*localX+s*localZ) >> 8),
                   16*(m->t[1]+dot(m->r[1],offset)),
                   bossZ+((c*localZ-s*localX) >> 8)};
}

static Point between(Point a, Point b, int weight)
{
    return (Point){a.x+((b.x-a.x)*weight >> 12), a.y+((b.y-a.y)*weight >> 12),
                   a.z+((b.z-a.z)*weight >> 12)};
}

static int nearestWeight(Point a, Point b, int x, int z)
{
    int dx = (b.x-a.x)/16, dz = (b.z-a.z)/16;
    int along = ((x-a.x)/16)*dx+((z-a.z)/16)*dz;
    int length = dx*dx+dz*dz;
    if (along <= 0) return 0;
    return along >= length ? 4096 : (int)((int64_t)along*4096/length);
}

static int distanceSquared(Point a, int x, int z)
{
    int dx = (a.x-x)/16, dz = (a.z-z)/16;
    return dx*dx+dz*dz;
}

static bool mouthExposed(Point throat, Point left, Point right, int x, int z)
{
    int view = direction(x-throat.x,z-throat.z);
    int leftAngle = angleDifference(direction(left.x-throat.x,left.z-throat.z),view);
    int rightAngle = angleDifference(direction(right.x-throat.x,right.z-throat.z),view);
    return leftAngle >= -64 && leftAngle < 1024 && rightAngle <= 64 &&
           rightAngle > -1024 && leftAngle-rightAngle >= 114;
}

SplitHeadContact splitHeadContact(int *x, int *z)
{
    SplitHeadContact hit = {0};
    if (!health || bossState == Seizing || abs(*x-bossX) >= 20480 || abs(*z-bossZ) >= 20480) {
        hurtSound = false;
        return hit;
    }

    const Matrix *rig = skeleton();
    int c = cosLerp(bossYaw*8), s = sinLerp(bossYaw*8);
    Point left = landmark(&rig[19],c,s,-36,5,113);
    Point right = landmark(&rig[23],c,s,36,5,113);
    Point edge[] = {
        between(landmark(&rig[17],c,s,31,30,93), landmark(&rig[21],c,s,-31,30,93),2048),
        left,
        landmark(&rig[19],c,s,69,65,69),
        landmark(&rig[2],c,s,169,83,327),
        landmark(&rig[3],c,s,209,190,-114),
        landmark(&rig[7],c,s,-209,190,-114),
        landmark(&rig[2],c,s,-169,83,327),
        landmark(&rig[23],c,s,-69,65,69),
        right,
    };
    bool exposed = bossState == Biting && !blend &&
                   mouthExposed(landmark(&rig[2],c,s,0,-69,251),left,right,*x,*z);
    if (exposed && bossFrame >= 31*4096 && bossFrame < 37*4096 &&
        distanceSquared((Point){bossX,0,bossZ},*x,*z) < 844*844) {
        int radius = HarryRadius/16;
        if (bossFrame < 33*4096) radius = (radius*(bossFrame-31*4096)) >> 13;
        Point a = between(edge[0],left,nearestWeight(edge[0],left,*x,*z));
        Point b = between(edge[0],right,nearestWeight(edge[0],right,*x,*z));
        if (distanceSquared(a,*x,*z) < radius*radius && distanceSquared(b,*x,*z) < radius*radius) {
            bossState = Seizing;
            heading = bossYaw;
            setClip(HoldBite,36);
            sound(BiteContactTone);
            hit.fatal = true;
            return hit;
        }
    }
    unsigned firstEdge = exposed ? 0 : 2;
    if (!exposed) edge[8] = between(left,right,2048);
    bool inside = false;
    unsigned closest = firstEdge;
    int best = INT32_MAX;
    Point point = {0};
    for (unsigned i = firstEdge, j = 8; i < 9; j = i++) {
        Point a = edge[j], b = edge[i];
        int dx = (b.x-a.x)/16, dz = (b.z-a.z)/16;
        int px = (*x-a.x)/16, pz = (*z-a.z)/16;
        int cross = dx*pz-dz*px;
        if ((a.z > *z) != (b.z > *z) && (cross > 0) == (b.z > a.z)) inside = !inside;
        Point nearest = between(a,b,nearestWeight(a,b,*x,*z));
        int square = distanceSquared(nearest,*x,*z);
        if (square < best) {
            best = square;
            point = nearest;
            closest = j;
        }
    }
    int depth = sqrt32(best)*16;
    if (!inside && depth >= HarryRadius) {
        hurtSound = false;
        return hit;
    }
    int dx = *x-point.x, dz = *z-point.z;
    if (!depth) {
        // Fall back to the outward normal when Harry is exactly on the edge.
        Point a = edge[closest], b = edge[closest == 8 ? firstEdge : closest+1];
        dx = b.z-a.z;
        dz = a.x-b.x;
        depth = (int)sqrt32(distanceSquared(a,b.x,b.z))*16;
        if (!depth) return hit;
        inside = false;
    }
    int correction = inside ? -HarryRadius-depth : HarryRadius-depth;
    int pushX = dx*correction/depth, pushZ = dz*correction/depth;
    collisionMove(x,z,pushX,pushZ,0);

    if (bossState == Biting && bossFrame < 34*4096 && (closest < 2 || closest > 6))
        return hit;
    int pressureX = abs(pushX) > 32 ? follow(0,(abs(pushX)-32)/16,96) : 0;
    int pressureZ = abs(pushZ) > 32 ? follow(0,(abs(pushZ)-32)/16,96) : 0;
    int force = sqrt32(pressureX*pressureX*pressureX*pressureX + pressureZ*pressureZ*pressureZ*pressureZ);
    hit.damage = force*(force > 84 ? 4 : 64);
    hit.stagger = force > 55;
    if (hit.stagger) {
        hit.pushYaw = direction(pushX,pushZ);
        if (!hurtSound) sound(HurtTone);
        hurtSound = true;
    } else hurtSound = false;
    return hit;
}

static unsigned randomQ12(void)
{
    pelletRng = pelletRng*1664525u+1013904223u;
    return pelletRng >> 20;
}

void splitHeadShot(int x, int z, int yaw)
{
    if (!vertexCount || !health || arenaIntroActive() ||
        abs(x-bossX) > ShotRange+BossRadius || abs(z-bossZ) > ShotRange+BossRadius) return;

    const Matrix *pose = skeleton();
    int c = cosLerp(bossYaw*8), s = sinLerp(bossYaw*8);
    // The throat and jaw tips define the opening seen from Harry's position.
    Point throat = landmark(&pose[2],c,s,0,-69,251);
    Point left = landmark(&pose[19],c,s,-36,5,113);
    Point right = landmark(&pose[23],c,s,36,5,113);
    bool vulnerable = mouthExposed(throat,left,right,x,z);
    Point top = throat;
    Point bottom = landmark(&pose[2],c,s,0,237,166);
    int radius = 2458;
    if (vulnerable) {
        top = between((Point){bossX,throat.y,bossZ},throat,3072);
        bottom.x = top.x;
        bottom.z = top.z;
    } else {
        Point rear = landmark(&pose[1],c,s,0,-70,-183);
        // MAP1_S05 places its hit cylinder on the nearest side of the body.
        Point leftPoint = between(throat,left,nearestWeight(throat,left,x,z));
        Point rightPoint = between(throat,right,nearestWeight(throat,right,x,z));
        Point rearPoint = between(throat,rear,nearestWeight(throat,rear,x,z));
        int leftDistance = distanceSquared(leftPoint,x,z);
        int rightDistance = distanceSquared(rightPoint,x,z);
        int rearWeight = nearestWeight(throat,rear,x,z);
        int rearDistance = distanceSquared(rearPoint,x,z);
        if (rearDistance < leftDistance && rearDistance < rightDistance) {
            int weight = rearWeight < 3686 ? rearWeight : 3686;
            top = between(throat,rear,weight);
            bottom = between(bottom,landmark(&pose[1],c,s,0,149,-319),weight);
        } else {
            bool byLeft = leftDistance <= rightDistance;
            int weight = nearestWeight(throat,between(left,right,2048),x,z);
            if (weight > 3481) weight = 3481;
            Point side = byLeft ? left : right;
            top = between(throat,side,weight);
            bottom = between(bottom,landmark(&pose[byLeft ? 19 : 23],c,s,byLeft ? -36 : 36,136,22),weight);
            radius -= 1024*weight >> 12;
        }
    }

    // Start around Harry's hands at the PS1 firing keyframe. Auto-aim
    // acquires the same cylinder the pellets test.
    int dx = (top.x-x)/16, dz = (top.z-z)/16;
    int distance = sqrt32(dx*dx+dz*dz)*16;
    int angle = direction(dx,dz);
    bool locked = distance < 40960 && abs(angleDifference(angle,yaw)) <= 569 &&
                  !wheelBlocks(x,z,top.x,top.z,WheelRadius/16);
    if (locked) yaw = angle;
    enum { MuzzleY = -5440, MuzzleAhead = 768, RingStep = 341 };
    x += (sinLerp(yaw*8)*MuzzleAhead) >> 12;
    z += (cosLerp(yaw*8)*MuzzleAhead) >> 12;
    dx = (top.x-x)/16;
    dz = (top.z-z)/16;
    int pitch = locked ? direction((top.y+bottom.y)/2-MuzzleY,distance-MuzzleAhead) : 0;

    // The original normal-difficulty shotgun uses twelve rays in a
    // 15-degree spread, and randomized damage of 87.5 to 112.5 percent.
    unsigned damageQ12 = 0;
    for (int pellet = 0; pellet < 12; pellet++) {
        int offset = (170*randomQ12()) >> 12;
        int ring = pellet*5*RingStep+((RingStep*((int)randomQ12()-2048)) >> 12);
        int heading = yaw+((offset*sinLerp(ring*8)) >> 12);
        int elevation = pitch+((offset*cosLerp(ring*8)) >> 12);
        int sx = sinLerp(heading*8), sz = cosLerp(heading*8);
        int center = (dx*sx+dz*sz) >> 8;
        int lateral = abs((dx*sz-dz*sx) >> 8);
        if (center <= 0 || lateral >= radius) continue;
        int halfWidth = sqrt32(radius*radius-lateral*lateral);
        int along = center-halfWidth;
        if (along < 0) along = 0;
        int vertical = sinLerp(elevation*8);
        int y = MuzzleY+((along*vertical) >> 12);
        if (y < top.y || y > bottom.y) {
            if (!vertical) continue;
            // A ray that missed the cylinder side can enter a cap.
            int cap = y < top.y ? top.y : bottom.y;
            along = (cap-MuzzleY)*4096/vertical;
            if (along < center-halfWidth || along > center+halfWidth || along < 0) continue;
        }
        if (along > ShotRange) continue;
        int hitX = x+((along*sx) >> 12), hitZ = z+((along*sz) >> 12);
        if (wheelBlocks(x,z,hitX,hitZ,WheelRadius/16)) continue;
        damageQ12 += 50*(18432-randomQ12())/4;
    }
    int damage = damageQ12 >> 12;
    if (!damage) return;
    if (vulnerable) damage *= 32;
    health = follow(health,0,damage);
    wounded |= vulnerable;
    if (health == 0) {
        bool mouthOpen = bossState == Biting;
        bossState = Falling;
        heading = bossYaw;
        setClip(mouthOpen ? FallOpen : FallClosed, mouthOpen ? 131 : 114);
        sound(DefeatTone);
    }
}

ARM_CODE void splitHeadDraw(unsigned color)
{
    if (!vertexCount) return;
    const Matrix *world = skeleton();
    static int16_t positions[sizeof vertices/sizeof vertices[0]][3];
    for (unsigned i = 0; i < vertexCount; i++) {
        const Vertex *v = &vertices[i];
        const Matrix *m = &world[v->bone];
        positions[i][0] = 8*(m->t[0]+dot(m->r[0],v->xyz));
        positions[i][1] = -8*(m->t[1]+dot(m->r[1],v->xyz));
        positions[i][2] = -8*(m->t[2]+dot(m->r[2],v->xyz));
    }
    RoomOrigin origin = roomOrigin();
    glPushMatrix();
    glTranslatef32((bossX-origin.x)/2,0,(origin.z-bossZ)/2);
    glRotateYi(-bossYaw*8);
    GFX_TEX_FORMAT = (128*1024 >> 3) | (TEXTURE_SIZE_128 << 20) | (TEXTURE_SIZE_128 << 23) |
                     (GL_RGB16 << 26);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_FRONT);
    glColor(color);
    bool open = first == Roar || first == Bite || first == HoldBite || first == FallOpen ||
                (first == Recoil && blend) || (first == FallClosed && blend);
    unsigned hiddenMesh = open ? ClosedMesh : OpenMesh;
    const Corner *c = corners;
    for (unsigned i = 0; i < batchCount; i++) {
        const Batch *b = &batches[i];
        if (b->palette & hiddenMesh) {
            c += b->count;
            continue;
        }
        GFX_PAL_FORMAT = 2*(FirstPalette+(b->palette & 3));
        glBegin(b->sides == 3 ? GL_TRIANGLES : GL_QUADS);
        for (unsigned j = 0; j < b->count; j++, c++) {
            const int16_t *p = positions[c->vertex];
            glTexCoord2t16(c->u << 4,c->v << 4);
            glVertex3v16(p[0],p[1],p[2]);
        }
        glEnd();
    }
    glPopMatrix(1);
}
