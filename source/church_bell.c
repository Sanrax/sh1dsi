// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S06 event 6 and paper map projection. Copyright (C) 2026 shdecompilations.
#include <nds.h>
#include "audio.h"
#include <stdlib.h>
#include <string.h>
#include "boiler_return.h"
#include "church_bell.h"
#include "collision.h"
#include "cinematic.h"
#include "player.h"

enum { MapStride = 512, MapHeight = 192, MapBytes = 2*MapStride*MapHeight, MaxMarker = 32*32,
       EntranceReveal = 66, FirstLine = 130, SecondLine = 254, TextEnd = 438,
       EntranceFade = 440, EntranceBlack = 478, MapReveal = 536, MapVisible = 554,
       PanStart = 591, PanLength = 122, MarkStart = 750, MarkLength = 128, MapFade = 968 };

static struct {
    uint32_t bytes;
    uint16_t repeat, rate;
    uint8_t volume, reserved[3];
} bell;
_Static_assert(sizeof bell == 12, "bell sound layout");
static uint8_t *bellSamples;
static int bellChannel = -1, bellVolume, bellPan;
static unsigned lobbyAge;
static Caption caption;

static struct {
    uint16_t palette[16];
    Glyph glyphs[48];
    unsigned count;
} dialogue[2];
static struct { uint16_t x, y, width, height; } marker;
static uint16_t markerInk[MaxMarker], markerBase[MaxMarker], *mapPixels;
static const CameraPose landingView = {436551, -14827, 185262, 447242, -5611, 176947};
static int bellAge = -1, fadeStart, fadeDuration, fadeDarkness, landingHeading;
static bool markedChurch, mapShown;
static uint8_t savedBank;

bool churchBellHasAudio(void) { return bellSamples != NULL; }

void churchBellUnloadAudio(void)
{
    if (bellChannel >= 0) audioStop(bellChannel);
    bellChannel = -1;
    audioFree(bellSamples);
    bellSamples = NULL;
    lobbyAge = 0;
}

bool churchBellLoadAudio(FILE *file)
{
    char magic[4];
    if (fread(magic, sizeof magic, 1, file) != 1 || memcmp(magic, "SHCB", 4)) return false;
    if (bellSamples) return fseek(file, sizeof bell+bell.bytes, SEEK_CUR) == 0;
    if (fread(&bell, sizeof bell, 1, file) != 1 ||
        !bell.bytes || bell.bytes > 64*1024 || (bell.bytes & 3) ||
        !bell.repeat || (bell.repeat & 1) || 2u*bell.repeat >= bell.bytes ||
        !bell.rate || bell.volume > 127) return false;
    bellSamples = malloc(bell.bytes);
    if (!bellSamples || fread(bellSamples, bell.bytes, 1, file) != 1) {
        churchBellUnloadAudio();
        return false;
    }
    DC_FlushRange(bellSamples, bell.bytes);
    return true;
}

void churchBellUpdateAudio(void)
{
    if (!bellSamples) return;
    RoomId room = roomCurrent();
    bool onFirstFloor = room == FirstFloor || room == SouthHall || room == SchoolLobby;
    int attenuation = onFirstFloor ? 1843 : boilerReturnBellAttenuation();
    if (room == BasementStair) {
        GameState pose;
        playerSavePose(&pose);
        attenuation = 1024 - collisionFloor(pose.x, pose.z).height/5;
    }
    if (room == SchoolLobby) {
        // MAP1_S06 begins reducing attenuation in chunk (2,0).
        if (lobbyAge < 135) lobbyAge++;
        attenuation = 1843*(135-lobbyAge)/135;
    } else {
        lobbyAge = 0;
    }
    if (room == SchoolStreet) attenuation = 0;
    if (attenuation >= 4080) return;
    int volume = bell.volume*(255-(attenuation >> 4))/255;
    // The stairwell and entrance share the same loop. The entrance shot
    // puts most of the source on the right in the original stereo mix.
    int pan = room == FirstFloor ? 92 : 64;
    if (bellChannel < 0) {
        bellChannel = audioPlayOwned(bellSamples, bellSamples, bell.bytes-2u*bell.repeat,
                                      bell.rate, volume, pan, true, bell.repeat/2);
    } else {
        if (volume != bellVolume) audioSetVolume(bellChannel, volume);
        if (pan != bellPan) audioSetPan(bellChannel, pan);
    }
    bellVolume = volume;
    bellPan = pan;
}

bool churchBellActive(void) { return bellAge >= 0; }
bool churchBellView(CameraPose *view)
{
    if (!churchBellActive()) return false;
    *view = landingView;
    return true;
}

bool churchBellMapActive(void) { return bellAge >= MapReveal; }
bool churchBellMarked(void) { return markedChurch; }
void churchBellRestore(bool marked) { markedChurch = marked; }

bool churchBellStart(FILE *file)
{
    if (!churchBellLoadAudio(file)) return false;
    for (unsigned i = 0; i < 2; i++) {
        uint16_t counts[2];
        if (fread(counts, sizeof counts, 1, file) != 1 || !counts[0] || counts[0] != counts[1] ||
            counts[0] > sizeof dialogue[i].glyphs/sizeof *dialogue[i].glyphs ||
            fread(dialogue[i].palette, sizeof dialogue[i].palette, 1, file) != 1 ||
            !glyphsRead(file, dialogue[i].glyphs, counts[0])) return false;
        dialogue[i].count = counts[0];
    }
    if (fread(&marker, sizeof marker, 1, file) != 1 || !marker.width || !marker.height ||
        marker.x+marker.width > MapStride || marker.y+marker.height > MapHeight ||
        marker.width*marker.height > MaxMarker ||
        fread(markerInk, sizeof *markerInk, marker.width*marker.height, file) != marker.width*marker.height)
        return false;
    mapPixels = malloc(MapBytes);
    if (!mapPixels || fread(mapPixels, MapBytes, 1, file) != 1 || fgetc(file) != EOF || ferror(file)) {
        free(mapPixels);
        mapPixels = NULL;
        return false;
    }
    cinematicBorderStart(BorderForce);
    bellAge = 0;
    caption = (Caption){0};
    fadeStart = MapFade;
    fadeDuration = 31;
    fadeDarkness = 0;
    landingHeading = playerRoadHeading();
    playerEnterChurchBell();
    return true;
}

static int sceneDarkness(void)
{
    if (bellAge < EntranceReveal) return 16*(EntranceReveal-bellAge)/EntranceReveal;
    if (bellAge < EntranceFade) return 0;
    if (bellAge < EntranceBlack) return 16*(bellAge-EntranceFade)/(EntranceBlack-EntranceFade);
    if (bellAge < MapReveal) return 16;
    if (bellAge < MapVisible) return 16*(MapVisible-bellAge)/(MapVisible-MapReveal);
    return 0;
}

static void releaseMap(void)
{
    if (mapShown) {
        bgHide(3);
        VRAM_D_CR = savedBank;
        bgInitHidden(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
        bgSetPriority(3, 0);
        mapShown = false;
    }
    free(mapPixels);
    mapPixels = NULL;
    bellAge = -1;
}

void churchBellCancel(void)
{
    releaseMap();
    churchBellUnloadAudio();
}

void churchBellTick(unsigned pressed)
{
    // NTSC-U VBlank trace, including the map seek under the blackout.
    ++bellAge;
    bool skip = (pressed & KEY_START) && bellAge > 2 &&
                (bellAge < EntranceBlack || bellAge >= MapReveal);
    bool advance = (pressed & (KEY_A|KEY_B)) && bellAge >= MarkStart+MarkLength;
    if (bellAge < fadeStart && (skip || advance)) {
        fadeStart = bellAge;
        fadeDuration = churchBellMapActive() ? 31 : 38;
        fadeDarkness = sceneDarkness();
    }
    if (bellAge >= fadeStart+fadeDuration) {
        cinematicBorderEnd();
        releaseMap();
        markedChurch = true;
        playerResumeSceneCamera(landingView, landingHeading, 4096/30, 4096);
        setBrightness(1, -16);
        return;
    }
    int darkness = sceneDarkness();
    if (bellAge >= fadeStart)
        darkness = fadeDarkness+(16-fadeDarkness)*(bellAge-fadeStart)/fadeDuration;
    setBrightness(1, -darkness);
}

static unsigned inkChannel(unsigned base, unsigned ink, unsigned shift, unsigned shade)
{
    int value = (int)(base >> shift & 31) - (int)((ink >> shift & 31)*shade >> 7);
    return value > 0 ? value : 0;
}

static void drawMap(int bg)
{
    static int lastShade;
    if (!mapShown) {
        bgHide(bg);
        bgHide(0);
        savedBank = VRAM_D_CR;
        vramSetBankD(VRAM_D_MAIN_BG_0x06020000);
        bgInitHidden(3, BgType_Bmp16, BgSize_B16_512x256, 0, 0);
        bgSetPriority(3, 0);
        DC_FlushRange(mapPixels, MapBytes);
        dmaCopyWords(3, mapPixels, bgGetGfxPtr(bg), MapBytes);
        for (unsigned y = 0; y < marker.height; y++)
            memcpy(markerBase + y*marker.width, mapPixels+(marker.y+y)*MapStride+marker.x, 2*marker.width);
        free(mapPixels);
        mapPixels = NULL;
        lastShade = 0;
        mapShown = true;
        bgShow(bg);
    }
    int scroll = bellAge-PanStart;
    if (scroll < 0) scroll = 0;
    if (scroll > PanLength) scroll = PanLength;
    bgSetScroll(bg, scroll*8/5, 0);
    bgUpdate();
    int shade = bellAge-MarkStart;
    if (shade < 0) shade = 0;
    if (shade > MarkLength) shade = MarkLength;
    if (shade == lastShade) return;
    lastShade = shade;
    uint16_t *pixels = bgGetGfxPtr(bg);
    for (unsigned y = 0; y < marker.height; y++) {
        uint16_t *row = pixels + (marker.y+y)*MapStride+marker.x;
        for (unsigned x = 0; x < marker.width; x++) {
            unsigned i = y*marker.width+x, base = markerBase[i], ink = markerInk[i];
            row[x] = BIT(15) | RGB15(inkChannel(base, ink, 0, shade), inkChannel(base, ink, 5, shade),
                                    inkChannel(base, ink, 10, shade));
        }
    }
}

void churchBellDraw(int bg)
{
    if (churchBellMapActive()) {
        drawMap(bg);
        return;
    }
    int line = bellAge < FirstLine || bellAge >= TextEnd ? -1 : bellAge >= SecondLine;
    if (line < 0) {
        captionDraw(&caption, bg, NULL, NULL, 0);
        return;
    }
    const Glyph *text = dialogue[line].glyphs;
    unsigned count = glyphsVisible(text, dialogue[line].count, bellAge-(line ? SecondLine : FirstLine));
    captionDraw(&caption, bg, text, dialogue[line].palette, count);
}
