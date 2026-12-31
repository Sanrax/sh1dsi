// SPDX-License-Identifier: GPL-3.0-only
// Adapted from the school inspections and the MAP1_S02 and MAP1_S03 events.
// Copyright (C) 2026 shdecompilations
#include "cinematic.h"
#include "music.h"
#include <nds.h>
#include "audio.h"
#include "field_audio.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "glyph.h"
#include "inspection.h"
#include "lighting.h"
#include "game_state.h"
#include "player.h"

const CameraPose slotView = {248176, -3399, 75120, 232529, -5939, 79216};

typedef struct {
    uint16_t count, length, palette[16];
} PageHeader;

typedef struct {
    PageHeader header;
    Glyph glyphs[64];
} Message;
_Static_assert(offsetof(Message, glyphs) == 36, "inspection message layout");

typedef struct {
    Background scene;
    Message lock, inscription;
} Art;
enum { ClockTen, EmptySun, EmptyMoon, FilledSun, FilledMoon, ClockTwelve, ClockFive };

unsigned towerFlags(void) { return activeGame.flags & TowerFlags; }

bool towerCanPlace(TowerPoint point)
{
    if (point == GoldenSun) return inventoryAmount(ItemGoldMedallion) && !(activeGame.flags & SunPlaced);
    if (point == SilverMoon) return inventoryAmount(ItemSilverMedallion) && !(activeGame.flags & MoonPlaced);
    return false;
}

static bool readPage(FILE *file, PageHeader *header, Glyph *glyphs, unsigned capacity)
{
    return fread(header, sizeof *header, 1, file) == 1 &&
           header->length && header->length <= header->count && header->count <= capacity &&
           glyphsRead(file, glyphs, header->count);
}

static bool readMessage(FILE *file, Message *text)
{
    return readPage(file, &text->header, text->glyphs, sizeof text->glyphs/sizeof text->glyphs[0]) &&
           text->header.count == text->header.length;
}

static bool readMessageAt(FILE *file, uint32_t offset, unsigned first, Message *text)
{
    return offset >= first && offset < first+16*1024 &&
           !fseek(file, offset, SEEK_SET) && readMessage(file, text);
}

static bool readImage(FILE *file, unsigned header, unsigned image, Background *out)
{
    return !fseek(file, header+image*sizeof *out, SEEK_SET) && fread(out, sizeof *out, 1, file) == 1;
}

static bool readTower(const char *dir, TowerPoint point, Art *art, Background *filled)
{
    char path[64], magic[4];
    snprintf(path, sizeof path, "%s/tower.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHT", 3) &&
              (magic[3] == '1' || magic[3] == '2');
    bool updated = ok && magic[3] == '2';
    unsigned count = updated ? 6 : 4;
    uint32_t messages[6];
    unsigned header = sizeof magic + count*sizeof messages[0];
    unsigned firstMessage = header + (updated ? 7 : 3)*sizeof(Background);
    unsigned image = point-TowerDoor, message = point;
    if (updated && !filled) {
        if (point == TowerDoor) {
            if (activeGame.flags & MoonPlaced) { image = ClockFive; message = 5; }
            else if (activeGame.flags & SunPlaced) { image = ClockTwelve; message = 4; }
        } else if (point == GoldenSun && (activeGame.flags & SunPlaced)) image = FilledSun;
        else if (point == SilverMoon && (activeGame.flags & MoonPlaced)) image = FilledMoon;
    }
    ok = ok && (!filled || updated) && fread(messages, sizeof messages[0], count, file) == count &&
         readImage(file, header, image, &art->scene) &&
         readMessageAt(file, messages[message], firstMessage, &art->inscription);
    if (ok && point == TowerDoor) ok = readMessageAt(file, messages[0], firstMessage, &art->lock);
    if (ok && filled) ok = readImage(file, header, point == GoldenSun ? FilledSun : FilledMoon, filled);
    fclose(file);
    return ok;
}

static unsigned input(void)
{
    swiWaitForVBlank();
    musicUpdate(false);
    scanKeys();
    return keysDown();
}

static void fade(unsigned frames, bool darken)
{
    for (unsigned i = 1; i <= frames; i++) {
        input();
        int shade = 16*i/frames;
        setBrightness(1, darken ? -shade : shade-16);
    }
}

static void waitFrames(unsigned frames)
{
    for (unsigned i = 0; i < frames; i++) input();
}

typedef struct {
    int bg;
    uint8_t bank;
    uint16_t control, alpha;
    uint16_t *pixels;
} InspectionOverlay;

static void drawMessageGlyph(uint16_t *screen, const PageHeader *text, const Glyph *g, bool highlight)
{
    for (unsigned y = 0; y < 14; y++) {
        uint16_t *row = screen+(g->y+y)*256+g->x;
        for (unsigned x = 0; x < 11; x++) {
            unsigned ink = g->mask[y][x];
            if (!ink) continue;
            uint16_t color = text->palette[ink];
            if (highlight) color = RGB15(color & 31, 0, 0);
            else if (g->ink == 1 || (g->ink == 2 && text->length == text->count))
                color = glyphColor(color, g->ink);
            row[x] = color | BIT(15);
        }
    }
}

static void blendInspection(unsigned step)
{
    REG_BLDALPHA = step | ((16-step) << 8);
}

static void rollText(uint16_t *screen, const PageHeader *text, const Glyph *glyphs,
                     unsigned interval, const InspectionOverlay *overlay)
{
    unsigned shown = 0, age = 0, elapsed = 0;
    for (;;) {
        unsigned keys = input() & (KEY_A | KEY_B);
        if (overlay && elapsed < 32) blendInspection(++elapsed/2);
        if (shown == text->length && keys) return;
        if (++age < interval && !keys) continue;
        age = 0;
        unsigned goal = keys || shown+2 > text->length ? text->length : shown+2;
        while (shown < goal) {
            drawMessageGlyph(screen, text, &glyphs[shown], false);
            if (overlay) drawMessageGlyph(overlay->pixels, text, &glyphs[shown], false);
            shown++;
        }
        if (shown == text->length && text->length < text->count) return;
    }
}

static void showMessageAcrossViews(uint16_t *screen, const Message *text, unsigned interval,
                                   const InspectionOverlay *overlay)
{
    rollText(screen, &text->header, text->glyphs, interval, overlay);
}

static void showMessage(uint16_t *screen, const Message *text, unsigned interval)
{
    showMessageAcrossViews(screen, text, interval, NULL);
}

static void drawModulated(uint16_t *screen, const Background *image, unsigned gamma)
{
    uint16_t colors[256], dithered[256];
    for (unsigned i = 0; i < 256; i++) {
        unsigned c = image->palette[i];
        unsigned r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
        r = r*gamma/128;
        g = g*gamma/128;
        b = b*gamma/128;
        colors[i] = RGB15(r, g, b);
        dithered[i] = RGB15(r-(r != 0), g-(g != 0), b-(b != 0));
    }
    // At neutral modulation only the negative PS1 dither entries change
    // a 5-bit channel. Use the phase of the sampled PS1 screen pixel.
    for (unsigned y = 0; y < 192; y++) {
        unsigned v = (2*y+1)*5/8;
        for (unsigned x = 0; x < 256; x++) {
            unsigned u = (2*x+1)*5/8;
            unsigned index = image->pixels[y*256+x];
            screen[y*256+x] = BIT(15) | (((u^v)&1) ? colors[index] : dithered[index]);
        }
    }
}

static void drawBackground(uint16_t *screen, const Background *image)
{
    drawModulated(screen, image, 128);
}

static InspectionOverlay openInspectionOverlay(const Background *image)
{
    InspectionOverlay overlay = {.bank = VRAM_D_CR, .control = REG_BLDCNT, .alpha = REG_BLDALPHA};
    vramSetBankD(VRAM_D_MAIN_BG_0x06020000);
    overlay.bg = bgInitHidden(2, BgType_Bmp16, BgSize_B16_256x256, 8, 0);
    bgSetPriority(overlay.bg, 0);
    bgSetPriority(3, 1);
    overlay.pixels = bgGetGfxPtr(overlay.bg);
    drawBackground(overlay.pixels, image);
    return overlay;
}

static void startInspectionBlend(const InspectionOverlay *overlay)
{
    REG_BLDCNT = BLEND_ALPHA | BLEND_SRC_BG2 | BLEND_DST_BG3;
    blendInspection(0);
    bgShow(overlay->bg);
}

static void finishInspectionBlend(const InspectionOverlay *overlay, uint16_t *screen)
{
    if (screen) dmaCopy(overlay->pixels, screen, 256*192*2);
    bgHide(overlay->bg);
    REG_BLDCNT = overlay->control;
    REG_BLDALPHA = overlay->alpha;
    VRAM_D_CR = overlay->bank;
    bgInitHidden(2, BgType_Bmp8, BgSize_B8_256x256, 4, 0);
}

static bool readHand(const char *dir, Art *art)
{
    char path[64], magic[4];
    snprintf(path, sizeof path, "%s/hand.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHV1", 4) &&
              fread(&art->scene, sizeof art->scene, 1, file) == 1 &&
              readMessage(file, &art->inscription) && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    return ok;
}

static uint16_t *openScreen(void)
{
    // A 16-bit inspection image overlaps the 8-bit lighting mask in VRAM A.
    lightingScreen(false);
    int bg = bgInitHidden(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    bgSetPriority(bg, 0);
    return bgGetGfxPtr(bg);
}

static void closeScreen(void)
{
    int bg = bgInitHidden(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    bgSetPriority(bg, 0);
    bgShow(0);
}

Background *inspectionLoadPicture(FILE *file)
{
    char magic[4];
    if (!file || !fread(magic, sizeof magic, 1, file) || memcmp(magic, "SHBG", 4)) return NULL;
    Background *image = malloc(sizeof *image);
    if (image && fread(image, sizeof *image, 1, file)) return image;
    free(image);
    return NULL;
}

static struct {
    uint16_t *screen;
    const Background *image;
    Caption caption;
    unsigned gamma;
    InspectionOverlay overlay;
} picture;

void inspectionHidePicture(void)
{
    if (!picture.screen) return;
    if (picture.overlay.pixels) finishInspectionBlend(&picture.overlay, NULL);
    closeScreen();
    memset(&picture, 0, sizeof picture);
}

void inspectionPicture(const Background *image, unsigned gamma, const Glyph *text,
                       const uint16_t *palette, unsigned count)
{
    if (!picture.screen) {
        picture.screen = openScreen();
        bgHide(0);
    }
    if (picture.overlay.pixels) {
        finishInspectionBlend(&picture.overlay, picture.screen);
        picture.overlay.pixels = NULL;
        picture.gamma = 128;
        picture.caption = (Caption){0};
    }
    Caption *caption = &picture.caption;
    if (picture.image != image || caption->page != text || count < caption->drawn || gamma != picture.gamma) {
        picture.image = image;
        picture.gamma = gamma;
        *caption = (Caption){.page = text};
        drawModulated(picture.screen, image, gamma);
    }
    if (count > caption->drawn) {
        PageHeader page = {.count = count, .length = count};
        memcpy(page.palette, palette, sizeof page.palette);
        while (caption->drawn < count)
            drawMessageGlyph(picture.screen, &page, text+caption->drawn++, false);
    }
    bgShow(3);
}

typedef struct { unsigned selected, age; } Answer;

// Frame-driven equivalent of the modal inspection crossfade. Restore
// the texture bank on normal completion and on cinematic cancellation.
void inspectionTransition(const Background *from, const Background *to, unsigned step)
{
    if (!picture.overlay.pixels) {
        inspectionPicture(from, 128, NULL, NULL, 0);
        picture.overlay = openInspectionOverlay(to);
        picture.image = to;
        startInspectionBlend(&picture.overlay);
    }
    blendInspection(step/2);
}

static void drawAnswer(uint16_t *screen, const PageHeader *page, const Glyph *glyphs, Answer answer)
{
    for (unsigned i = page->length; i < page->count; i++) {
        bool bright = answer.age%30 < 15 && glyphs[i].ink == 2+answer.selected;
        drawMessageGlyph(screen, page, &glyphs[i], bright);
    }
}

static bool pollAnswer(Answer *answer, unsigned keys, bool *yes)
{
    if (keys & (KEY_A | KEY_B)) {
        *yes = !answer->selected && !(keys & KEY_B);
        fieldAudioPlay(*yes ? PromptConfirm : PromptCancel);
        return true;
    }
    answer->age++;
    if (keys & (answer->selected ? KEY_UP : KEY_DOWN)) {
        answer->selected ^= 1;
        answer->age = 0;
        fieldAudioPlay(PromptMove);
    }
    return false;
}

static bool chooseAnswer(uint16_t *screen, const PageHeader *page, const Glyph *glyphs)
{
    Answer answer = {0};
    bool yes;
    do {
        if (!(answer.age % 15)) drawAnswer(screen, page, glyphs, answer);
    } while (!pollAnswer(&answer, input(), &yes));
    return yes;
}

struct InspectionChoice {
    Message text;
    Answer answer;
    unsigned elapsed, shown;
};

InspectionChoice *inspectionLoadChoice(FILE *file)
{
    InspectionChoice *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    Message *m = &c->text;
    if (readPage(file, &m->header, m->glyphs, sizeof m->glyphs/sizeof *m->glyphs)) {
        unsigned options = 0;
        for (unsigned i = m->header.length; i < m->header.count; i++)
            options |= 1u << m->glyphs[i].ink;
        if (options == (BIT(2)|BIT(3))) return c;
    }
    free(c);
    return NULL;
}

bool inspectionChoiceTick(InspectionChoice *c, unsigned pressed, bool *accepted)
{
    unsigned length = c->text.header.length;
    if (c->shown == length) return pollAnswer(&c->answer, pressed, accepted);
    c->shown = pressed & (KEY_A|KEY_B) ? length : glyphsVisible(c->text.glyphs, length, ++c->elapsed);
    return false;
}

void inspectionChoiceDraw(const InspectionChoice *c, const Background *image)
{
    const Message *m = &c->text;
    inspectionPicture(image, 128, m->glyphs, m->header.palette, c->shown);
    if (c->shown == m->header.length)
        drawAnswer(picture.screen, &m->header, m->glyphs, c->answer);
}

// Keep only the current page in RAM. A trailing choice list belongs to
// the last page, and takes control only after the question has appeared.
static unsigned inspectPages(FILE *file, const Background *scene, unsigned first, unsigned end,
                             bool dim, bool *answer)
{
    enum { MaxGlyphs = 160 };
    PageHeader page;
    Glyph *glyphs = malloc(MaxGlyphs*sizeof *glyphs);
    if (!glyphs) return 0;
    uint16_t *screen = NULL;
    unsigned duration = 0;
    for (unsigned i = 0; i < end; i++) {
        if (!readPage(file, &page, glyphs, MaxGlyphs)) break;
        if (i < first) continue;
        bool question = answer && i+1 == end;
        if ((page.count > page.length) != question) break;
        if (!screen) {
            screen = openScreen();
            fade(18, true);
            bgHide(0);
        }
        drawBackground(screen, scene);
        if (dim && i > first) {
            for (unsigned k = 0; k < 256*192; k++)
                screen[k] = BIT(15) | ((screen[k] >> 1) & RGB15(15,15,15));
        }
        if (i == first) {
            bgShow(3);
            fade(18, false);
        }
        rollText(screen, &page, glyphs, 1, NULL);
        if (question) *answer = chooseAnswer(screen, &page, glyphs);
        if (i+1 == end) duration = 18;
    }
    if (screen) {
        fade(18, true);
        closeScreen();
    }
    free(glyphs);
    return duration;
}

unsigned scoreInspect(const char *dir)
{
    char path[64], magic[4];
    snprintf(path, sizeof path, "%s/score.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    Background *image = malloc(sizeof *image);
    unsigned fade = 0;
    if (image && fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHS1", 4) &&
        fread(image, sizeof *image, 1, file) == 1)
        fade = inspectPages(file, image, 0, 4, true, NULL);
    free(image);
    fclose(file);
    return fade;
}

unsigned pianoInspect(const char *dir, const Background *image, bool solved, bool *check)
{
    char path[64], magic[4];
    snprintf(path, sizeof path, "%s/pianotext.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    *check = false;
    unsigned fade = 0;
    if (fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHP1", 4))
        fade = solved ? inspectPages(file, image, 0, 1, false, NULL) :
                        inspectPages(file, image, 1, 4, false, check);
    fclose(file);
    return fade;
}

static void inspect(const Art *art, bool locked, unsigned roomFade, unsigned imageFade)
{
    uint16_t *screen = openScreen();
    if (locked) {
        // MAP1_S00 event 10 waits 0.3 s before the room message.
        waitFrames(21);
        dmaFillHalfWords(0, screen, 256*192*2);
        bgShow(3);
        showMessage(screen, &art->lock, 3);
        bgHide(3);
    }

    fade(roomFade, true);
    bgHide(0);
    drawBackground(screen, &art->scene);
    bgShow(3);
    fade(imageFade, false);
    showMessage(screen, &art->inscription, 1);
    fade(imageFade, true);

    closeScreen();
}

unsigned towerInspect(const char *dir, TowerPoint point)
{
    Art *art = malloc(sizeof *art);
    bool ok = art && readTower(dir, point, art, NULL);
    // USA trace from the prompt to black, then the image to full light.
    unsigned roomFade = point == TowerDoor ? 60 : 57;
    if (ok) inspect(art, point == TowerDoor, roomFade, 33);
    free(art);
    return ok ? roomFade : 0;
}

unsigned towerPlace(const char *dir, TowerPoint point, void (*playSound)(bool chime))
{
    Art *art = malloc(sizeof *art);
    Background *filled = malloc(sizeof *filled);
    if (!art || !filled || !readTower(dir, point, art, filled)) {
        free(filled);
        free(art);
        return 0;
    }
    fade(61, true);
    bgHide(0);
    uint16_t *screen = openScreen();
    drawBackground(screen, &art->scene);
    InspectionOverlay overlay = openInspectionOverlay(filled);
    free(filled);
    bgShow(3);
    fade(33, false);
    waitFrames(31);

    // Use both bitmap layers so the ARM9 only updates the blend weights.
    playSound(false);
    startInspectionBlend(&overlay);
    for (unsigned step = 1; step <= 16; step++) {
        input();
        blendInspection(step);
    }
    input();
    finishInspectionBlend(&overlay, screen);

    playSound(true);
    waitFrames(60);
    showMessage(screen, &art->inscription, 1);
    fade(33, true);
    closeScreen();
    activeGame.flags |= point == GoldenSun ? SunPlaced : MoonPlaced;
    free(art);
    return 57;
}

unsigned handInspect(const char *dir)
{
    Art *art = malloc(sizeof *art);
    bool ok = art && readHand(dir, art);
    if (ok) inspect(art, false, 57, 43);
    free(art);
    return ok ? 33 : 0;
}

unsigned teacherDirectoryInspect(const char *dir, bool hasKey)
{
    char path[64];
    snprintf(path, sizeof path, "%s/teacherdirectory.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    struct { char magic[4]; uint32_t messages[3]; } header;
    Art *art = malloc(sizeof *art);
    unsigned first = sizeof header+sizeof(Background);
    bool ok = art && fread(&header, sizeof header, 1, file) == 1 &&
              !memcmp(header.magic, "SHTD", 4) &&
              fread(&art->scene, sizeof art->scene, 1, file) == 1 &&
              readMessageAt(file, header.messages[hasKey], first, &art->inscription) &&
              (!hasKey || readMessageAt(file, header.messages[2], first, &art->lock));
    fclose(file);
    if (ok) {
        uint16_t *screen = openScreen();
        fade(29, true);
        bgHide(0);
        drawBackground(screen, &art->scene);
        bgShow(3);
        fade(29, false);
        showMessage(screen, &art->inscription, 1);
        if (hasKey) {
            drawBackground(screen, &art->scene);
            showMessage(screen, &art->lock, 1);
        }
        fade(29, true);
        closeScreen();
    }
    free(art);
    return ok ? 29 : 0;
}

static struct {
    Background image;
    Message text;
} *drainArt;
static enum { DrainIdle, DrainStopping, DrainKneeling, DrainReveal, DrainRising } drainPhase;
static unsigned drainReveal;
static bool drainPlug;

unsigned roofDrainFlags(void) { return activeGame.schoolFlags & RoofPuzzleFlags; }
void roofDrainSetFlags(unsigned flags) { activeGame.schoolFlags |= flags & RoofPuzzleFlags; }
bool roofDrainActive(void) { return drainPhase != DrainIdle; }

void roofDrainCancel(void)
{
    free(drainArt);
    drainArt = NULL;
    drainPhase = DrainIdle;
}

bool roofDrainCanPlug(DrainPoint point)
{
    return point == RubberBallDrain && inventoryAmount(ItemRubberBall) && !(activeGame.schoolFlags & RoofBallPlugged);
}

bool roofDrainStart(const char *dir, DrainPoint point, bool plug)
{
    enum { KeyHole, EmptyHole, PluggedHole, FlushedHole, DrainImageCount };
    enum { HangingKey, NothingSpecial, BallInPipe, BallUsed, KeyDownDrain, DrainMessageCount };
    bool plugged = activeGame.schoolFlags & RoofBallPlugged;
    unsigned image = point == HangingKeyDrain ? KeyHole : plugged || plug ? PluggedHole : EmptyHole;
    unsigned text = point == HangingKeyDrain ? HangingKey : plug ? BallUsed : plugged ? BallInPipe : NothingSpecial;
    if (point == HangingKeyDrain && (activeGame.schoolFlags & RoofKeyFlushed)) {
        image = FlushedHole;
        text = KeyDownDrain;
    }
    char path[64], magic[4];
    uint32_t messages[DrainMessageCount];
    snprintf(path, sizeof path, "%s/roofdrain.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    drainArt = malloc(sizeof *drainArt);
    bool ok = drainArt && fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHD", 3);
    bool extended = ok && magic[3] == '2';
    unsigned count = extended ? DrainMessageCount : DrainMessageCount-1;
    ok = ok && (extended || magic[3] == '1') && text < count &&
         fread(messages, sizeof messages[0], count, file) == count && playerLoadDrainAnimation(file);
    long firstImage = ok ? ftell(file) : -1;
    unsigned images = extended ? DrainImageCount : DrainImageCount-1;
    ok = firstImage >= 0 && readImage(file, firstImage, image, &drainArt->image) &&
         readMessageAt(file, messages[text], firstImage+images*sizeof(Background), &drainArt->text);
    fclose(file);
    if (!ok) {
        free(drainArt);
        drainArt = NULL;
        return false;
    }
    if (point == HangingKeyDrain) activeGame.schoolFlags |= RoofKeySeen;
    drainPlug = plug;
    drainPhase = DrainStopping;
    return true;
}

bool roofDrainTick(bool *revealRoom, void (*playSound)(void))
{
    *revealRoom = false;
    if (drainPhase == DrainStopping) {
        if (!playerStopped()) return playerTick(0, 0, PlayerMove);
        drainPhase = DrainKneeling;
    }
    if (drainPhase == DrainReveal) {
        if (--drainReveal == 0) drainPhase = DrainRising;
        return false;
    }
    PlayerAction action = drainPhase == DrainKneeling ? PlayerDrainKneel : PlayerDrainRise;
    bool redraw = playerTick(0, 0, action);
    if (!playerActionDone(action)) return redraw;
    if (drainPhase == DrainRising) {
        drainPhase = DrainIdle;
        return redraw;
    }

    // MAP1_S03 events 7 and 15 show the close-up after Harry kneels.
    fade(26, true);
    bgHide(0);
    if (drainPlug) {
        activeGame.schoolFlags |= RoofBallPlugged;
        playSound();
    }
    uint16_t *screen = openScreen();
    drawBackground(screen, &drainArt->image);
    bgShow(3);
    fade(23, false);
    showMessage(screen, &drainArt->text, 1);
    fade(23, true);
    closeScreen();
    free(drainArt);
    drainArt = NULL;
    drainReveal = RoofDrainRevealVBlanks;
    drainPhase = DrainReveal;
    *revealRoom = true;
    return true;
}

enum { SlotFirst, SlotRepeat, SlotSurprise, SlotClose, SlotMessages };
static Message insertMessage;
static enum { SlotInactive, SlotInsert, SlotMessage, SlotRecover, SlotBlackout } slotPhase;
static unsigned slotAge, slotShown;

static FILE *openSlot(const char *dir, uint32_t *inspection)
{
    char path[64], magic[4];
    snprintf(path, sizeof path, "%s/cardslot.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHR1", 4) &&
        fread(inspection, sizeof *inspection, 1, file) == 1 && *inspection >= 8 && *inspection < 16*1024)
        return file;
    fclose(file);
    return NULL;
}

unsigned slotInspect(const char *dir)
{
    typedef struct {
        Background view[2];
        Message text[SlotMessages];
    } SlotArt;
    uint32_t offset;
    SlotArt *art = malloc(sizeof *art);
    FILE *file = art ? openSlot(dir, &offset) : NULL;
    bool ok = file && !fseek(file, offset, SEEK_SET) && fread(art->view, sizeof art->view, 1, file) == 1;
    for (unsigned i = 0; ok && i < SlotMessages; i++) ok = readMessage(file, &art->text[i]);
    if (file) {
        ok = ok && fgetc(file) == EOF && !ferror(file);
        fclose(file);
    }
    if (!ok) {
        free(art);
        return 0;
    }

    fade(40, true);
    bgHide(0);
    uint16_t *screen = openScreen();
    drawBackground(screen, &art->view[0]);
    InspectionOverlay overlay = openInspectionOverlay(&art->view[1]);
    bgShow(3);
    fade(19, false);
    showMessage(screen, &art->text[gameEvent(&activeGame, CardSlotInspected) ? SlotRepeat : SlotFirst], 1);
    drawBackground(screen, &art->view[0]);
    startInspectionBlend(&overlay);
    if (!gameEvent(&activeGame, CardSlotInspected)) {
        showMessageAcrossViews(screen, &art->text[SlotSurprise], 1, &overlay);
        // Finish the authored transition if the player dismissed the line
        // while the two backgrounds were still blending.
        for (unsigned step = REG_BLDALPHA & 31; step < 16; step++) {
            waitFrames(2);
            blendInspection(step+1);
        }
    } else {
        for (unsigned step = 1; step <= 16; step++) {
            waitFrames(2);
            blendInspection(step);
        }
    }
    input();
    finishInspectionBlend(&overlay, screen);
    drawBackground(screen, &art->view[1]);
    showMessage(screen, &art->text[SlotClose], 1);
    fade(23, true);
    closeScreen();
    free(art);
    gameSetEvent(&activeGame, CardSlotInspected, true);
    return SlotRevealVBlanks;
}

bool slotUnlocked(void) { return gameEvent(&activeGame, PictureCardDoorOpened); }
bool slotActive(void) { return slotPhase != SlotInactive; }
void slotCancel(void) { slotPhase = SlotInactive; }

bool slotStart(const char *dir)
{
    if (slotUnlocked() || !inventoryAmount(ItemPictureCard)) return false;
    uint32_t offset;
    FILE *file = openSlot(dir, &offset);
    if (!file) return false;
    bool ok = playerLoadSlot(file) && readMessage(file, &insertMessage) && ftell(file) == (long)offset;
    fclose(file);
    if (!ok) return false;
    cinematicBorderStart(BorderForce);
    playerWarpForSlot();
    setBrightness(1, 0);
    slotPhase = SlotInsert;
    slotAge = slotShown = 0;
    return true;
}

bool slotTick(unsigned pressed, void (*playSound)(bool unlocked))
{
    slotAge++;
    switch (slotPhase) {
    case SlotInsert:
        if (slotAge < 19) break;
        if (slotAge < 117) {
            if (slotAge & 1) break;
            // The PS1 evaluates the cutscene bones at the 30 Hz draw cadence.
            unsigned age = slotAge-19;
            unsigned blend = age < 8 ? 4096-age*512 : 0;
            unsigned frame = age > 8 ? (age-8)*1024 : 0;
            if (frame > 20*4096) frame = 20*4096;
            playerSlotFrame(frame, blend);
            return true;
        }
        playerSlotFrame(20*4096, 0);
        playSound(false);
        slotPhase = SlotMessage;
        return true;
    case SlotMessage:
        if (pressed & (KEY_A | KEY_B)) {
            if (slotShown == insertMessage.header.count) {
                slotShown = 0;
                slotPhase = SlotRecover;
                slotAge = 0;
                playSound(true);
            } else slotShown = insertMessage.header.count;
        } else if (slotShown < insertMessage.header.count) {
            slotShown++;
        }
        break;
    case SlotRecover:
        if (slotAge >= 46) {
            playerSlotFrame(15*4096, 0);
            slotAge = 0;
            slotPhase = SlotBlackout;
            return true;
        } else if (slotAge >= 11 && (slotAge & 1)) {
            unsigned back = (slotAge-9)*4096*8/60;
            if (back > 5*4096) back = 5*4096;
            playerSlotFrame(20*4096-back, 0);
            return true;
        }
        break;
    case SlotBlackout:
        if (slotAge < 27) {
            setBrightness(1, -(int)(16*slotAge/27));
        } else {
            setBrightness(1, -16);
            cinematicBorderEnd();
            playerFinishSlot();
            gameSetEvent(&activeGame, PictureCardDoorOpened, true);
            slotPhase = SlotInactive;
            return true;
        }
        break;
    case SlotInactive:
        break;
    }
    return false;
}

void slotDrawPrompt(int bg)
{
    static unsigned drawn;
    if (!slotShown) {
        bgHide(bg);
        drawn = 0;
        return;
    }
    uint16_t *screen = bgGetGfxPtr(bg);
    if (!drawn) {
        dmaFillHalfWords(0, screen, 256*192);
        for (unsigned i = 1; i < 16; i++) {
            uint16_t white = insertMessage.header.palette[i] & 0x7fff;
            BG_PALETTE[i] = white;
            BG_PALETTE[16+i] = glyphColor(white, 1);
        }
    }
    if (slotShown > drawn) glyphsDraw(screen, insertMessage.glyphs+drawn, slotShown-drawn);
    drawn = slotShown;
    bgShow(bg);
}

// MAP1_S03 events 11 and 12 share the locker close-up.
typedef struct {
    uint32_t offset, bytes;
    uint16_t rate;
    uint8_t volume, pan;
} LockerTone;

static struct {
    Background scene;
    Message text;
    LockerTone sounds[3];
    uint8_t samples[];
} *lockerArt;

static unsigned lockerAge;
static int catDoorAngle, lockerChannel = -1;
static const CameraPose lockerCloseup = {-246415, -11059, 80936, -238100, -163, 71966};

bool lockerActive(void) { return lockerArt != NULL; }
int lockerAngle(void) { return catDoorAngle; }
unsigned lockerFlags(void) { return activeGame.lockerFlags; }

void lockerRestore(void)
{
    catDoorAngle = activeGame.lockerFlags ? -1792 : 0;
}

void lockerSetFlags(unsigned flags)
{
    activeGame.lockerFlags |= flags & LockerFlags;
    lockerRestore();
}

bool lockerStart(const char *dir)
{
    char path[64], magic[4];
    snprintf(path, sizeof path, "%s/locker.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    uint32_t bytes;
    bool ok = fread(magic, sizeof magic, 1, file) == 1 && !memcmp(magic, "SHLI", 4) &&
              fread(&bytes, sizeof bytes, 1, file) == 1 && bytes && bytes <= 64*1024;
    if (ok) lockerArt = malloc(sizeof *lockerArt + bytes);
    ok = ok && lockerArt && playerLoadLockerAnimation(file) &&
         fread(&lockerArt->scene, sizeof lockerArt->scene, 1, file) == 1 &&
         readMessage(file, &lockerArt->text) &&
         fread(lockerArt->sounds, sizeof lockerArt->sounds, 1, file) == 1;
    for (unsigned i = 0; ok && i < 3; i++) {
        const LockerTone *tone = &lockerArt->sounds[i];
        ok = tone->rate && tone->bytes && tone->volume <= 127 && tone->pan <= 127 &&
             !((tone->offset | tone->bytes) & 3) && tone->offset <= bytes && tone->bytes <= bytes-tone->offset;
    }
    ok = ok && fread(lockerArt->samples, 1, bytes, file) == bytes && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!ok) {
        audioFree(lockerArt);
        lockerArt = NULL;
        return false;
    }
    DC_FlushRange(lockerArt->samples, bytes);
    lockerAge = 0;
    return true;
}

static void playLockerSound(unsigned sound)
{
    if (lockerChannel >= 0) audioStop(lockerChannel);
    const LockerTone *tone = &lockerArt->sounds[sound];
    lockerChannel = audioPlayOwned(lockerArt, lockerArt->samples+tone->offset, tone->bytes,
                                  tone->rate, tone->volume, tone->pan, false, 0);
}

bool lockerView(CameraPose *out)
{
    if (!lockerActive() || activeGame.lockerFlags || lockerAge < 5) return false;
    *out = lockerCloseup;
    return true;
}

void lockerCancel(void)
{
    if (lockerChannel >= 0) audioStop(lockerChannel);
    lockerChannel = -1;
    audioFree(lockerArt);
    lockerArt = NULL;
    lockerRestore();
}

static void finishLocker(bool first)
{
    if (first) playerBeginLocker();
    activeGame.lockerFlags |= CatLockerOpened;
    lockerCancel();
    if (first) {
        cinematicBorderEnd();
        playerFinishLockerCamera(lockerCloseup);
    }
    setBrightness(1, -16);
}

static void showLockerPicture(bool first)
{
    fade(26, true);
    bgHide(0);
    uint16_t *screen = openScreen();
    drawBackground(screen, &lockerArt->scene);
    if (first) waitFrames(40);
    bgShow(3);
    fade(first ? 31 : 26, false);
    showMessage(screen, &lockerArt->text, 1);
    fade(24, true);
    closeScreen();
}

bool lockerTick(unsigned pressed)
{
    if (activeGame.lockerFlags) {
        showLockerPicture(false);
        finishLocker(false);
        return true;
    }
    // Original USA replay clock in NTSC VBlanks. The held pose reverses
    // clip 56 at one keyframe per second while the door opens.
    unsigned age = ++lockerAge;
    if ((pressed & KEY_START) && age >= 5) {
        finishLocker(true);
        return true;
    }
    if (age < 5) return playerTick(0, 0, PlayerMove);
    if (age == 5) {
        cinematicBorderStart(BorderFade);
        playerBeginLocker();
    }
    if (age < 133) return playerTick(0, 0, PlayerMove);

    if (age < 199) {
        unsigned frame = age < 139 ? 0 : (age-139)*12*4096/60;
        unsigned blend = age < 139 ? 4096*(139-age)/6 : 0;
        playerLockerFrame(false, frame < 11*4096 ? frame : 11*4096, blend);
        // Small rattles while Harry reaches. Both visible leaves share a hinge.
        if (age >= 156 && age <= 192)
            catDoorAngle = age < 168 ? -(int)(age-156)*2 : -(int)(192-age);
        if (age == 168 || age == 192) playLockerSound(1);
    } else {
        unsigned elapsed = age < 205 ? 0 : age-205;
        unsigned frame = elapsed < 420 ? 7*4096 - elapsed*4096/60 : 0;
        unsigned blend = age < 205 ? 4096*(205-age)/6 : 0;
        playerLockerFrame(true, frame, blend);
        if (age >= 201 && age <= 211)
            catDoorAngle = age < 203 ? -16 : -(int)(211-age)*4;
        if (age == 203 || age == 211) playLockerSound(0);
    }
    if (age >= 395 && (age & 1)) {
        int speed = -40960 + (int)((age-395)/2)*544;
        catDoorAngle += (speed < -8192 ? speed : -8192) >> 12;
    }
    if (age == 407) playLockerSound(2);
    if (age == 577) {
        showLockerPicture(true);
        finishLocker(true);
        return true;
    }
    return (age & 1) != 0;
}
