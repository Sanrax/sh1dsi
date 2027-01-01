// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_COLLISION_CEILING_H
#define SH1_COLLISION_CEILING_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    int16_t x, z; // Whole metres, relative to the map origin.
    uint8_t width, depth;
    int16_t height;
} CeilingRegion;

typedef struct {
    CeilingRegion regions[200]; // s_MapOverlayHdr.collisionTriggers
    unsigned count, nearby;
    uint8_t active[20];
    int playerX, playerZ;
} CollisionCeilings;

typedef struct { int distance, height; } CeilingHit;
bool collisionCeilingsRead(CollisionCeilings *map, FILE *file);
void collisionCeilingsSelect(CollisionCeilings *map, int playerX, int playerZ);
CeilingHit collisionCeiling(const CollisionCeilings *map, int x, int z, int dx, int dz);
#endif
