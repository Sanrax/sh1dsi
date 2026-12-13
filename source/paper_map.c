// SPDX-License-Identifier: GPL-3.0-only
// Paper-map cell projection from func_80067914. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "paper_map.h"
#include "field_controls.h"
#include "options.h"
#include "room.h"

enum { Width = 256, Height = 384, ViewHeight = 192, Cell = 40*4096 };
enum { PaperTown, PaperBasement, PaperGround, PaperUpper, PaperRoof, PaperPages };
typedef struct {
    uint16_t palette[256];
    uint8_t pixels[Height][Width];
} MapArt;
typedef struct { int x, y; } MapPoint;

static int pageForRoom(RoomId room)
{
    MapOverlay overlay = roomOverlay(room);
    if (overlay == MapChurch || overlay == MapOldTown) return PaperTown;
    switch (room) {
    case BasementStair: case BoilerRoom: case OtherworldBasementStair: case OtherworldBasementStorage:
    case OtherworldBoilerRoom: case SplitHeadArena: case TowerPassage:
        return PaperBasement;
    case SchoolRooftop: case RoofStairs:
        return PaperRoof;
    default:
        return overlay == MapSchoolUpper || overlay == MapOtherworldUpper ? PaperUpper : PaperGround;
    }
}

static int cellIndex(int position)
{
    int cell = position / Cell;
    return position < 0 && position % Cell ? cell-1 : cell;
}

static bool project(const GameState *pose, int page, MapPoint *point, int *yaw)
{
    int x = pose->x, z = pose->z, cellX = cellIndex(x), cellZ = cellIndex(z);
    int u, v;
    *yaw = pose->yaw;
    if (page == PaperTown) {
        if (pose->room == BalkanChurch) {
            u = 38; v = 50;
            *yaw += 2048;
        } else if (cellZ < 4 || (cellZ < 6 && cellX >= -1 && cellX < 1)) {
            u = x/8192+19; v = -z/8192+1;
        } else if (cellX == -2 && cellZ == 8) {
            u = 116; v = 47; // Orridge Bridge control room.
        } else if (cellX == 3 && cellZ == 7) {
            u = -58; v = 73; // Gordon house.
        } else if (cellX == 1 && cellZ == 9) {
            u = -63; v = 73;
        } else return false;
    } else {
        static const int8_t anchor[8][7][2] = {
            {{0,0}, {0,0}, {-43,90}, {-48,72}, {-51,42}, {-48,-32}, {-47,68}},
            {{0,0}, {0,0}, {-1,82}, {-33,-2}, {-8,-80}, {64,-80}, {0,0}},
            {{0,0}, {-36,-74}, {72,80}, {37,1}, {28,-80}, {104,-75}, {0,0}},
            {{31,-3}, {33,-43}, {32,56}, {112,32}, {112,-32}, {0,0}, {54,1}},
            {{66,100}, {65,65}, {-48,88}, {-48,72}, {-43,37}, {-48,-32}, {0,0}},
            {{64,65}, {111,77}, {4,83}, {-28,-2}, {0,0}, {68,84}, {0,0}},
            {{0,0}, {0,0}, {32,80}, {47,1}, {-4,-82}, {32,-80}, {0,0}},
            {{0,0}, {0,0}, {32,56}, {107,32}, {117,-32}, {89,-80}, {64,1}}
        };
        if (cellX < -4 || cellX > 3 || cellZ < -2 || cellZ > 4) return false;
        int direction = cellX == -2 && cellZ == 0 ? -1 : 1;
        u = anchor[cellX+4][cellZ+2][0]+(x-cellX*Cell-Cell/2)/(direction*819);
        v = anchor[cellX+4][cellZ+2][1]-(z-cellZ*Cell-Cell/2)/(direction*819);
        if (direction < 0) *yaw += 2048;
    }
    *point = (MapPoint){160+u, 240+2*v};
    return true;
}

static int edge(MapPoint a, MapPoint b, int x, int y)
{
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}

static void drawMarker(MapArt *art, MapPoint point, int yaw)
{
    int s = sinLerp((yaw&4095)*8), c = cosLerp((yaw&4095)*8);
    const int offset[3][2] = {{6*s,-6*c}, {4*c-6*s,4*s+6*c}, {-4*c-6*s,-4*s+6*c}};
    MapPoint vertex[3];
    for (unsigned i = 0; i < 3; i++) {
        vertex[i] = (MapPoint){(point.x+(offset[i][0]>>12))*4/5,
                               (point.y+2*(offset[i][1]>>12))*4/5};
    }
    int orientation = edge(vertex[0], vertex[1], vertex[2].x, vertex[2].y);
    if (!orientation) return;
    point.x = point.x*4/5;
    point.y = point.y*4/5;
    art->palette[254] = RGB15(2,2,2);
    art->palette[255] = RGB15(0,28,24);
    for (int y = point.y-14; y <= point.y+14; y++) {
        if ((unsigned)y >= Height) continue;
        for (int x = point.x-9; x <= point.x+9; x++) {
            if ((unsigned)x >= Width) continue;
            int a = edge(vertex[0], vertex[1], x, y);
            int b = edge(vertex[1], vertex[2], x, y);
            int c = edge(vertex[2], vertex[0], x, y);
            if ((orientation > 0 && a >= 0 && b >= 0 && c >= 0) ||
                (orientation < 0 && a <= 0 && b <= 0 && c <= 0))
                art->pixels[y][x] = abs(a) > 4 && abs(b) > 4 && abs(c) > 4 ? 255 : 254;
        }
    }
}

static bool loadPage(FILE *file, MapArt *art, int page)
{
    return !fseek(file, 4+page*(long)sizeof *art, SEEK_SET) && fread(art, sizeof *art, 1, file) == 1;
}

static int boundScroll(int scroll)
{
    return scroll < 0 ? 0 : scroll > Height-ViewHeight ? Height-ViewHeight : scroll;
}

bool paperMapShow(FILE *file, int bg, const GameState *pose)
{
    char magic[4];
    if (!file || fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHPM", 4))
        return false;
    MapArt *art = malloc(sizeof *art);
    if (!art) return false;
    int current = pageForRoom(pose->room), page = current, drawn = -1, top = 0, oldTop = -1;
    bool valid = true;
    bgHide(0);
    for (;;) {
        if (page != drawn) {
            valid = loadPage(file, art, page);
            if (!valid) break;
            MapPoint marker;
            int yaw;
            top = 0;
            if (page == current && project(pose, page, &marker, &yaw)) {
                drawMarker(art, marker, yaw);
                top = boundScroll(marker.y*4/5-ViewHeight/2);
            }
            memcpy(BG_PALETTE, art->palette, sizeof art->palette);
            DC_FlushRange(art->pixels, sizeof art->pixels);
            drawn = page;
            oldTop = -1;
        }
        if (top != oldTop) {
            dmaCopyWords(3, art->pixels[top], bgGetGfxPtr(bg), Width*ViewHeight);
            bgShow(bg);
            oldTop = top;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned pressed = keysDown(), held = keysHeld();
        if (fieldKeys(pressed, optionsCurrent()) & (KEY_X | KEY_B)) break;
        if (page != PaperTown) {
            if ((pressed & KEY_L) && page > PaperBasement) page--;
            if ((pressed & KEY_R) && page < PaperPages-1) page++;
        }
        top = boundScroll(top+2*(!!(held & KEY_DOWN)-!!(held & KEY_UP)));
    }
    bgHide(bg);
    free(art);
    return valid;
}
