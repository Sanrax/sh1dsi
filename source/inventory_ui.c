// SPDX-License-Identifier: GPL-3.0-only
// Adapted from USA 1.1 item_screens_3.c, Gfx_Inventory_HealthStatusDraw.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "field_audio.h"
#include "weapon.h"
#include "inventory_ui.h"
#include "inspection.h"
#include "lighting.h"
#include "menu_screen.h"

enum { Strip = 70, Bottom = 175, IconWidth = 52, IconHeight = 40,
       FaceTop = 12, FaceWidth = 72, FaceHeight = 60, Condition = MenuCustom,
       Frame = MenuCustom+12, Corner = MenuCustom+13 };
typedef struct {
    uint8_t id, pad[3];
    char name[32], description[96];
    uint8_t icon[IconHeight][IconWidth];
} Tile;

typedef struct {
    char magic[4];
    uint32_t count;
    uint16_t palette[MenuWhite];
    uint8_t portrait[FaceHeight][FaceWidth];
    uint8_t shades[12][49];
    uint8_t dim[256];
    Tile tiles[];
} Art;
_Static_assert(sizeof(Art) == 5556 && sizeof(Tile) == 2212, "inventory package layout");

static MenuScreen *screen;
static Art *art;
static Background *itemPicture;
static bool active, visible, dirty, examining, commandFocus;
static unsigned selection, command, scan, divider;
static const char *feedback;

static const Tile *tile(ItemId id)
{
    for (unsigned i = 0; i < art->count; i++)
        if (art->tiles[i].id == id) return &art->tiles[i];
    return NULL;
}

static bool loadArt(const char *dir)
{
    char path[64];
    snprintf(path, sizeof path, "%s/inventory.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    struct { char magic[4]; uint32_t count; } header;
    bool ok = fread(&header, sizeof header, 1, file) == 1 && !memcmp(header.magic, "SHI2", 4) &&
              header.count && header.count <= 128;
    size_t bytes = ok ? sizeof(Art)+header.count*sizeof(Tile) : 0;
    art = ok ? malloc(bytes) : NULL;
    ok = art && fread((uint8_t *)art+sizeof header, bytes-sizeof header, 1, file) == 1 &&
         fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!ok) return false;
    memcpy(art, &header, sizeof header);
    for (int y = 0; y < FaceHeight; y++)
        for (int x = 0; x < FaceWidth; x++)
            if (art->portrait[y][x] >= 49) return false;
    for (unsigned i = 0; i < art->count; i++) {
        const Tile *t = &art->tiles[i];
        if (!inventoryPackaged(t->id) || (i && t->id <= art->tiles[i-1].id) ||
            !memchr(t->name, 0, sizeof t->name) || !memchr(t->description, 0, sizeof t->description))
            return false;
    }
    for (unsigned i = 1; i <= UINT8_MAX; i++)
        if (inventoryPackaged(i) && !tile(i)) return false;
    return true;
}

bool inventoryUiActive(void) { return active; }

static void closePicture(void)
{
    if (!itemPicture) return;
    inspectionHidePicture();
    free(itemPicture);
    itemPicture = NULL;
}

// USA item_screens_2.c, InvCmdId_Look. Notes use the event TIM again
// without the map script, subtitles, voice or inventory reward.
static bool examine(const InventoryView *view, ItemId item)
{
    const char *name = item == ItemNoteToSchool ? "toschool" :
                       item == ItemNoteDoghouse ? "stkennel" : NULL;
    if (name) {
        if (view->flashlightAllowed && !view->flashlightOn && lightingDark()) {
            inventoryUiResult("Too dark to see.", false);
            return true;
        }
        char path[64];
        snprintf(path, sizeof path, "%s/%s.dat", view->dir, name);
        FILE *file = fopen(path, "rb");
        itemPicture = inspectionLoadPicture(file);
        if (file) fclose(file);
        if (!itemPicture) return false;
        inspectionPicture(itemPicture, 128, NULL, NULL, 0);
    }
    examining = true;
    feedback = NULL;
    dirty = true;
    return true;
}

void inventoryUiHide(void)
{
    closePicture();
    active = visible = false;
    if (screen) menuClose(screen);
    else setBrightness(2, -16);
    screen = NULL;
    free(art);
    art = NULL;
}

void inventoryUiResult(const char *message, bool reopen)
{
    closePicture();
    if (reopen && !active) {
        weaponCheckUnlocks();
        scan = 64;
    }
    active |= reopen;
    feedback = message;
    command = 0;
    examining = commandFocus = false;
    dirty = true;
}

static unsigned commands(const InventoryView *view, ItemId item, InventoryAction list[3])
{
    if (!item) return 0;
    unsigned n = 0;
    switch (inventoryItemKind(item)) {
    case ItemKey: case ItemMedicine: list[n++] = InventoryUse; break;
    case ItemSwitch:
        if (item == ItemPocketRadio) list[n++] = view->radioOn ? InventoryTurnOff : InventoryTurnOn;
        else if (view->flashlightAllowed) list[n++] = view->flashlightOn ? InventoryTurnOff : InventoryTurnOn;
        break;
    case ItemWeapon: list[n++] = InventoryEquip; break;
    default: break;
    }
    if (weaponStock(item).canReload) list[n++] = InventoryReload;
    list[n++] = InventoryLook;
    return n;
}

static void selectionFrame(int x, int y, int w, int h)
{
    menuBar(screen, x, y, w, 1, Frame);
    menuBar(screen, x, y+h-1, w, 1, Frame);
    menuBar(screen, x, y, 1, h, Frame);
    menuBar(screen, x+w-1, y, 1, h, Frame);
    menuBar(screen, x-2, y-2, w/2, 1, Corner);
    menuBar(screen, x-2, y-2, 1, h/2, Corner);
    menuBar(screen, x+w+2-w/2, y+h+1, w/2, 1, Corner);
    menuBar(screen, x+w+1, y+h+2-h/2, 1, h/2, Corner);
}

static void icon(const Tile *entry, int cx, int cy, int w, int h, bool dim)
{
    // Nearest sample at pixel centers, including the enlarged Look view.
    int sy = 0, v = IconHeight;
    for (int y = 0; y < h; y++) {
        while (v >= 2*h) { sy++; v -= 2*h; }
        v += 2*IconHeight;
        uint8_t *out = screen->pixels+(cy-h/2+y)*256+cx-w/2;
        const uint8_t *src = entry->icon[sy];
        if (w == IconWidth && !dim) { memcpy(out, src, IconWidth); continue; }
        int sx = 0, u = IconWidth;
        for (int x = 0; x < w; x++) {
            while (u >= 2*w) { sx++; u -= 2*w; }
            u += 2*IconWidth;
            out[x] = dim ? art->dim[src[sx]] : src[sx];
        }
    }
}

static void button(int center, int y, const char *label)
{
    menuGradientBar(screen, center-39, y-3, 78, 7);
    menuCaption(screen, center, y-5, label);
}

static void portrait(void)
{
    int line = ((int)scan-30)*FaceHeight/134;
    for (int row = 0; row < FaceHeight; row++) {
        int distance = row-line;
        uint8_t *out = screen->pixels+(row+FaceTop)*256+8;
        const uint8_t *src = art->portrait[row];
        for (int col = 0; col < FaceWidth; col++) {
            uint8_t index = src[col];
            if (!index && distance >= -12 && distance < 0)
                index = Condition+12+distance;
            else if ((unsigned)distance < 12)
                index = art->shades[distance][index];
            out[col] = index;
        }
    }
}

static void animateStatus(unsigned step)
{
    // Inventory is paused. Advance the original 164-step sweep at half
    // the display rate without feeding time back to the field simulation.
    if (++divider & 1) return;
    scan = (scan+step)%164;
    portrait();
    unsigned offset = FaceTop*256, bytes = FaceHeight*256;
    DC_FlushRange(screen->pixels+offset, bytes);
    dmaCopyWords(3, screen->pixels+offset, (uint8_t *)bgGetGfxPtr(screen->bg)+offset, bytes);
}

static void status(const InventoryView *view)
{
    button(43, 8, "Status");
    button(128, 8, "Equipment");
    button(213, 8, "Command");
    int red = view->condition.red, green = view->condition.green;
    for (int i = 0; i < 12; i++)
        screen->palette[Condition+i] = RGB15(red*(i+1)/12, green*(i+1)/12, 0);
    portrait();
    ItemId weapon = view->equippedWeapon;
    if (weapon) {
        const Tile *entry = tile(weapon);
        icon(entry, 128, 29, 40, 30, false);
        menuCenter(screen, 128, 43, MenuWhite, entry->name);
        WeaponStock stock = weaponStock(weapon);
        if (!stock.ammo) return;
        char ammo[20];
        snprintf(ammo, sizeof ammo, "%u / %u", stock.loaded,
                 inventoryStoredAmount(view->items, stock.ammo));
        menuCenter(screen, 128, 55, MenuWhite, ammo);
    }
}

static void stripArrows(void)
{
    for (int x = 0; x < 7; x++) {
        int half = x/2;
        for (int i = 0; i < 2; i++) {
            int left = 74+x+7*i;
            unsigned gray = MenuWhite+13-x;
            menuBar(screen, left, Strip+29-half, 1, 2*half+1, gray);
            menuBar(screen, 255-left, Strip+29-half, 1, 2*half+1, gray);
        }
    }
}

// Neighbours wrap with the same ordering as the D-pad. For small
// inventories show each object only once, keeping the selection centered.
static bool slotAt(int offset, unsigned count, unsigned *slot)
{
    int n = (int)count;
    if (!n || offset < -(n-1)/2 || offset > n/2) return false;
    *slot = ((int)selection+n+offset)%n;
    return true;
}

static void itemStrip(const InventoryView *view, unsigned count)
{
    static const int centers[] = {17, 53, 128, 203, 239};
    if (commandFocus) selectionFrame(172, 2, 82, 65);
    else {
        selectionFrame(99, Strip, 58, 58);
        stripArrows();
    }
    for (int i = 0; i < 5; i++) {
        unsigned slot;
        if (!slotAt(i-2, count, &slot)) continue;
        const ItemStack *item = &view->items->slots[slot];
        bool focus = slot == selection;
        int cx = centers[i];
        bool outer = i == 0 || i == 4;
        icon(tile(item->id), cx, Strip+28, focus ? IconWidth : outer ? 28 : 40,
             focus ? IconHeight : outer ? 22 : 30, outer);
        if (item->count > 1 || inventoryItemKind(item->id) == ItemAmmo) {
            char qty[4];
            snprintf(qty, sizeof qty, "%u", item->count);
            int x = cx+(focus ? 25 : 13)-menuWidth(screen, qty);
            int y = Strip+(focus ? 45 : 40);
            menuBar(screen, x-1, y, menuWidth(screen, qty)+2, 11, 0);
            menuCompact(screen, x, y, qty);
        }
    }
}

static void draw(const InventoryView *view, unsigned count, ItemId item,
                 const InventoryAction *list, unsigned n)
{
    static const char *labels[] = {"", "Use", "Equip", "Reload", "On", "Off", "Look"};
    memset(screen->pixels, 0, sizeof screen->pixels);
    status(view);
    for (unsigned i = 0; i < n; i++) {
        int y = 16+i*17;
        if (command == i) menuColorBand(screen, 178, y+4, 70, 7, MenuHighlight);
        const char *name = labels[list[i]];
        if (list[i] == InventoryEquip && view->equippedWeapon == item) name = "Unequip";
        menuText(screen, 184, y+2, MenuWhite, name);
    }
    const Tile *entry = tile(item);
    if (examining && entry) {
        menuBar(screen, 0, FaceTop, 256, 110, 0);
        icon(entry, 128, 67, 130, 100, false);
    } else itemStrip(view, count);
    char index[16];
    snprintf(index, sizeof index, "No.   %u", selection+1);
    menuCompact(screen, 3, 123, index);
    menuCompact(screen, 3, 134, "Name:");
    if (entry) {
        menuCompact(screen, 45, 134, entry->name);
        ItemKind kind = inventoryItemKind(item);
        if (kind == ItemSwitch) {
            bool on = item == ItemPocketRadio ? view->radioOn : view->flashlightOn;
            menuCompact(screen, 202, 134, on ? "==On==" : "==Off==");
        } else if (item == ItemHyperBlaster) {
            menuCompact(screen, 182, 134, "==Use OK==");
        } else if (kind == ItemAmmo || kind == ItemMedicine || weaponStock(item).ammo) {
            unsigned amount = kind == ItemWeapon ? weaponStock(item).loaded : view->items->slots[selection].count;
            char stock[12];
            snprintf(stock, sizeof stock, "%u", amount);
            menuCompact(screen, 185, 134, "Stock:");
            menuCompact(screen, 250-menuWidth(screen, stock), 134, stock);
        }
        menuCompact(screen, 6, 145, feedback ? feedback : entry->description);
    }
    button(43, 183, "Option");
    button(128, 183, examining ? "Back" : "Exit");
    button(213, 183, "Map");
}

static bool redraw(const InventoryView *view, unsigned count, ItemId item,
                   const InventoryAction *list, unsigned n)
{
    if (!screen) {
        screen = menuOpen(view->dir, -1);
        if (!screen) return false;
        menuCyan(screen);
        for (int i = 0; i < 16; i++)
            screen->palette[MenuHighlight+i] = RGB15(0, 20*i/15, 9*i/15);
        screen->palette[Frame] = RGB15(12,12,31);
        screen->palette[Corner] = RGB15(19,19,31);
    }
    if (active) {
        if (!art && !loadArt(view->dir)) return false;
        memcpy(screen->palette, art->palette, sizeof art->palette);
        draw(view, count, item, list, n);
    } else {
        memset(screen->pixels, 0, sizeof screen->pixels);
        button(43, 183, "Inventory");
        button(213, 183, "Map");
    }
    menuPresent(screen);
    if (!active) {
        // Leave only the field shortcuts in sub VRAM.
        free(screen);
        free(art);
        screen = NULL;
        art = NULL;
    }
    visible = true;
    dirty = false;
    return true;
}

InventoryIntent inventoryUiUpdate(const InventoryView *view, unsigned pressed, bool available)
{
    InventoryIntent intent = {0};
    if (!available) {
        if (visible || active) inventoryUiHide();
        return intent;
    }
    if (active && !examining && visible && !dirty) animateStatus(view->condition.scanStep);
    if (visible && !dirty && (!pressed || (!active && !(pressed & (KEY_TOUCH|KEY_X))))) return intent;
    int x = -1, y = -1;
    if (pressed & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        x = touch.px;
        y = touch.py;
    }
    if (y >= Bottom && x >= 172) pressed |= KEY_X;
    if (pressed & KEY_X) return (InventoryIntent){InventoryMap, ItemNone};
    if (!active && y >= Bottom && x < 96) inventoryUiResult(NULL, true);
    else if (active) {
        if (y >= Bottom) pressed |= x < 86 ? KEY_SELECT : KEY_B;
        if (pressed & KEY_SELECT) {
            inventoryUiHide();
            inventoryUiResult(NULL, true);
            return (InventoryIntent){InventoryOptions, ItemNone};
        }
        if (examining && !(pressed & KEY_START) && (pressed & (KEY_A|KEY_B|KEY_Y|KEY_TOUCH))) {
            inventoryUiResult(NULL, false);
            pressed = 0;
            x = y = -1;
        } else if (pressed & (KEY_START|KEY_B)) {
            active = false;
            inventoryUiResult(NULL, false);
            fieldAudioPlay(PromptCancel);
        }
    }
    unsigned count = 0;
    while (count < InventorySlots && view->items->slots[count].id) count++;
    if (selection >= count) selection = count ? count-1 : 0;
    if (active && count && !examining) {
        unsigned previous = selection;
        int step = !!(pressed & KEY_RIGHT)-!!(pressed & KEY_LEFT);
        if (y >= Strip && y < Strip+58) {
            int offset = x < 36 ? -2 : x < 70 ? -1 : x >= 220 ? 2 : x >= 186 ? 1 : 0;
            if (offset) {
                unsigned next;
                if (slotAt(offset, count, &next)) selection = next;
            } else if (x < 97 || x >= 159) step = x < 97 ? -1 : 1;
        }
        if (step) selection = (selection+count+step)%count;
        if (selection != previous || (commandFocus && (step || (y >= Strip && y < Strip+58)))) {
            inventoryUiResult(NULL, false);
            fieldAudioPlay(PromptMove);
        }
    }
    ItemId item = count ? view->items->slots[selection].id : ItemNone;
    InventoryAction list[3];
    unsigned n = commands(view, item, list);
    if (command >= n) command = 0;
    if (active && n && !examining) {
        int step = !!(pressed & KEY_DOWN)-!!(pressed & KEY_UP);
        if (step || (x >= 172 && y >= 0 && y < 16)) {
            command = (command+n+step)%n;
            commandFocus = true;
            fieldAudioPlay(PromptMove);
            dirty = true;
        }
        if (x >= 172 && y >= 16 && y < 16+(int)n*17) {
            command = (y-16)/17;
            pressed |= KEY_A;
        }
        InventoryAction action = pressed & KEY_Y ? InventoryLook :
                                 pressed & KEY_A ? list[command] : InventoryIdle;
        if (action == InventoryLook) {
            if (!examine(view, item)) return (InventoryIntent){InventoryFailed, item};
        } else if (action) intent = (InventoryIntent){action, item};
    }
    if ((!visible || dirty) && !redraw(view, count, item, list, n)) {
        inventoryUiHide();
        return (InventoryIntent){InventoryFailed, ItemNone};
    }
    return intent;
}
